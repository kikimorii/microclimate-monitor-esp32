#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_SHT4x.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <math.h>
#include "melody.h"

// ==================================================
// CONFIGURATION
// ==================================================

// I2C
constexpr uint8_t SDA_PIN = 21;
constexpr uint8_t SCL_PIN = 22;

// OLED
constexpr uint8_t SCREEN_WIDTH = 128;
constexpr uint8_t SCREEN_HEIGHT = 64;
constexpr uint8_t OLED_ADDRESS = 0x3C;
constexpr uint8_t PAGE_COUNT = 6;

// RGB LED
constexpr uint8_t RED_PIN = 25;
constexpr uint8_t GREEN_PIN = 26;
constexpr uint8_t BLUE_PIN = 27;

// Buzzer
constexpr uint8_t BUZZER_PIN = 33;

// Button
constexpr uint8_t BUTTON_PIN = 32;
constexpr uint8_t ALARM_BUTTON_PIN = 14;
constexpr uint32_t DEBOUNCE_TIME = 30;
constexpr uint32_t DOUBLE_CLICK_TIME = 350;
constexpr uint32_t LONG_PRESS_TIME = 3000;

// Measurement settings
constexpr uint32_t MEASUREMENT_INTERVAL = 2000;
constexpr uint32_t HISTORY_DURATION = 300000;
constexpr uint16_t HISTORY_SIZE =
    HISTORY_DURATION / MEASUREMENT_INTERVAL + 1;

// Climate thresholds
constexpr float TEMP_NORMAL_MIN = 20.0;
constexpr float TEMP_NORMAL_MAX = 24.0;
constexpr float TEMP_CRITICAL_MIN = 18.0;
constexpr float TEMP_CRITICAL_MAX = 27.0;

constexpr float HUM_NORMAL_MIN = 40.0;
constexpr float HUM_NORMAL_MAX = 60.0;
constexpr float HUM_CRITICAL_MIN = 30.0;
constexpr float HUM_CRITICAL_MAX = 70.0;

// Firmware
constexpr char FIRMWARE_VERSION[] = "v0.1.2";

// ==================================================
// DEVICES
// ==================================================

Adafruit_SHT4x sht4;

Adafruit_SSD1306 display(
    SCREEN_WIDTH,
    SCREEN_HEIGHT,
    &Wire,
    -1
);

// ==================================================
// DEVICE STATE
// ==================================================

float temperature = 0.0;
float humidity = 0.0;

bool sensorInitialized = false;
bool sensorOK = false;
bool displayEnabled = true;
bool wasCritical = false;
bool alarmAcknowledged = false;
bool alarmLastRawState = HIGH;
bool alarmStableState = HIGH;
uint32_t alarmLastDebounceTime = 0;

uint8_t currentPage = 0;

uint32_t lastMeasurement = 0;

bool resetMessageActive = false;
uint32_t resetMessageTime = 0;

// ==================================================
// BUTTON STATE
// ==================================================

bool lastRawState = HIGH;
bool stableState = HIGH;
bool longPressHandled = false;

uint32_t lastDebounceTime = 0;
uint32_t pressStartTime = 0;
uint32_t lastReleaseTime = 0;

uint8_t clickCount = 0;

// ==================================================
// STATISTICS
// ==================================================

struct Statistics {
    float minimum = 0.0;
    float maximum = 0.0;
    double sum = 0.0;
    uint32_t count = 0;

    void add(float value) {
        if (count == 0) {
            minimum = value;
            maximum = value;
        } else {
            if (value < minimum) minimum = value;
            if (value > maximum) maximum = value;
        }

        sum += value;
        count++;
    }

    float average() const {
        return count > 0 ? sum / count : 0.0;
    }

    void reset() {
        minimum = 0.0;
        maximum = 0.0;
        sum = 0.0;
        count = 0;
    }
};

Statistics temperatureStats;
Statistics humidityStats;

// ==================================================
// MEASUREMENT HISTORY
// ==================================================

struct Measurement {
    float temperature;
    float humidity;
    uint32_t timestamp;
};

Measurement history[HISTORY_SIZE];

uint16_t historyIndex = 0;
uint16_t historyCount = 0;

void addHistory() {
    history[historyIndex] = {
        temperature,
        humidity,
        millis()
    };

    historyIndex =
        (historyIndex + 1) % HISTORY_SIZE;

    if (historyCount < HISTORY_SIZE) {
        historyCount++;
    }
}

void resetStatistics() {
    temperatureStats.reset();
    humidityStats.reset();

    historyIndex = 0;
    historyCount = 0;

    // Start with the current valid measurement
    if (sensorOK) {
        temperatureStats.add(temperature);
        humidityStats.add(humidity);
        addHistory();
    }

    Serial.println("Statistics reset");
}

// ==================================================
// RGB LED CONTROL
// ==================================================

void setColor(bool red, bool green, bool blue) {
    digitalWrite(RED_PIN, red ? HIGH : LOW);
    digitalWrite(GREEN_PIN, green ? HIGH : LOW);
    digitalWrite(BLUE_PIN, blue ? HIGH : LOW);
}

// ==================================================
// CLIMATE ANALYSIS
// ==================================================

const char* getClimateStatus() {
    if (!sensorOK) {
        return "ERROR";
    }

    if (
        temperature < TEMP_CRITICAL_MIN ||
        temperature > TEMP_CRITICAL_MAX ||
        humidity < HUM_CRITICAL_MIN ||
        humidity > HUM_CRITICAL_MAX
    ) {
        return "CRITICAL";
    }

    if (temperature < TEMP_NORMAL_MIN) {
        return "COLD";
    }

    if (temperature > TEMP_NORMAL_MAX) {
        return "WARM";
    }

    if (humidity < HUM_NORMAL_MIN) {
        return "DRY";
    }

    if (humidity > HUM_NORMAL_MAX) {
        return "HUMID";
    }

    return "NORMAL";
}

void updateClimateLED() {
    const char* status = getClimateStatus();

    if (strcmp(status, "ERROR") == 0) {
        // Purple
        setColor(true, false, true);

    } else if (strcmp(status, "CRITICAL") == 0) {
        // Red
        setColor(true, false, false);

    } else if (strcmp(status, "NORMAL") == 0) {
        // Green
        setColor(false, true, false);

    } else {
        // Yellow
        setColor(true, true, false);
    }
}

// ==================================================
// BUZZER CONTROL
// ==================================================

void updateBuzzer() {
    // An invalid measurement does not clear an existing alarm.
    if (!sensorOK) {
        return;
    }

    bool isCritical =
        strcmp(getClimateStatus(), "CRITICAL") == 0;

    if (!isCritical) {
        if (wasCritical) {
            stopMelody();
            Serial.println("Critical climate alarm cleared");
        }
        alarmAcknowledged = false;
    } else if (!wasCritical) {
        alarmAcknowledged = false;
        startMelody(BUZZER_PIN);
        Serial.println("Critical climate alarm");
    }

    wasCritical = isCritical;
}

void handleAlarmButton() {
    uint32_t now = millis();
    bool rawState = digitalRead(ALARM_BUTTON_PIN);

    if (rawState != alarmLastRawState) {
        alarmLastRawState = rawState;
        alarmLastDebounceTime = now;
    }

    if (now - alarmLastDebounceTime >= DEBOUNCE_TIME &&
        rawState != alarmStableState) {
        alarmStableState = rawState;

        if (alarmStableState == LOW && wasCritical &&
            !alarmAcknowledged) {
            alarmAcknowledged = true;
            stopMelody();
            Serial.println("Critical climate alarm acknowledged");
        }
    }
}

// ==================================================
// SENSOR
// ==================================================

bool initializeSensor() {
    sensorInitialized = sht4.begin();

    if (!sensorInitialized) {
        sensorOK = false;
        Serial.println("SHT41 not found");
        return false;
    }

    sht4.setPrecision(SHT4X_HIGH_PRECISION);
    sht4.setHeater(SHT4X_NO_HEATER);

    Serial.println("SHT41 initialized");

    return true;
}

bool readSensor() {
    // Retry initialization if the sensor is unavailable
    if (!sensorInitialized) {
        if (!initializeSensor()) {
            sensorOK = false;
            updateClimateLED();
            return false;
        }
    }

    sensors_event_t humidityEvent;
    sensors_event_t temperatureEvent;

    if (!sht4.getEvent(
        &humidityEvent,
        &temperatureEvent
    )) {
        sensorOK = false;
        sensorInitialized = false;

        Serial.println("Measurement error");

        updateClimateLED();
        return false;
    }

    float newTemperature =
        temperatureEvent.temperature;

    float newHumidity =
        humidityEvent.relative_humidity;

    // Validate measurements
    if (
        !isfinite(newTemperature) ||
        !isfinite(newHumidity) ||
        newTemperature < -40.0 ||
        newTemperature > 125.0 ||
        newHumidity < 0.0 ||
        newHumidity > 100.0
    ) {
        sensorOK = false;

        Serial.println("Invalid sensor data");

        updateClimateLED();
        return false;
    }

    temperature = newTemperature;
    humidity = newHumidity;

    sensorOK = true;

    // Update statistics
    temperatureStats.add(temperature);
    humidityStats.add(humidity);

    // Save measurement history
    addHistory();

    // Update RGB LED
    updateClimateLED();

    // Serial Monitor output
    Serial.printf(
        "Temperature: %.2f C | "
        "Humidity: %.2f %% | "
        "Status: %s | "
        "Samples: %lu\n",
        temperature,
        humidity,
        getClimateStatus(),
        static_cast<unsigned long>(
            temperatureStats.count
        )
    );

    return true;
}

// ==================================================
// DISPLAY UTILITIES
// ==================================================

void drawCenteredText(
    const char* text,
    int y,
    uint8_t textSize
) {
    display.setTextSize(textSize);

    int16_t x1, y1;
    uint16_t width, height;

    display.getTextBounds(
        text, 0, y,
        &x1, &y1,
        &width, &height
    );

    int x = (SCREEN_WIDTH - width) / 2;

    display.setCursor(x, y);
    display.print(text);
}

void drawHeader(const char* title) {
    display.fillRect(
        0, 0,
        SCREEN_WIDTH, 11,
        SSD1306_WHITE
    );

    display.setTextColor(SSD1306_BLACK);

    drawCenteredText(title, 2, 1);

    display.setTextColor(SSD1306_WHITE);
}

void drawPageIndicator(uint8_t page) {
    for (uint8_t i = 0; i < PAGE_COUNT; i++) {
        int x = SCREEN_WIDTH - 3 - (PAGE_COUNT - 1 - i) * 6;

        if (i == page) {
            display.fillCircle(
                x, 57, 2, SSD1306_WHITE
            );
        } else {
            display.drawCircle(
                x, 57, 2, SSD1306_WHITE
            );
        }
    }
}

void drawTemperatureIcon(int x, int y) {
    display.drawRoundRect(
        x + 2, y,
        4, 9, 2,
        SSD1306_WHITE
    );

    display.fillCircle(
        x + 4, y + 9,
        3, SSD1306_WHITE
    );

    display.drawFastVLine(
        x + 4, y + 3,
        6, SSD1306_WHITE
    );
}

void drawHumidityIcon(int x, int y) {
    display.fillTriangle(
        x + 4, y,
        x, y + 7,
        x + 8, y + 7,
        SSD1306_WHITE
    );

    display.fillCircle(
        x + 4, y + 7,
        4, SSD1306_WHITE
    );
}

void drawCardValue(
    float value,
    int x,
    const char* unit
) {
    char buffer[16];

    if (sensorOK) {
        snprintf(
            buffer,
            sizeof(buffer),
            "%.1f",
            value
        );
    } else {
        snprintf(buffer, sizeof(buffer), "--");
    }

    // Smaller font for values that do not fit
    uint8_t textSize =
        strlen(buffer) <= 4 ? 2 : 1;

    display.setTextSize(textSize);

    display.setCursor(
        x + 4,
        textSize == 2 ? 33 : 38
    );

    display.print(buffer);

    display.setTextSize(1);
    display.setCursor(x + 53, 39);
    display.print(unit);
}

// ==================================================
// PAGE 1: MAIN DASHBOARD
// ==================================================

void drawDashboard() {
    drawHeader("MICROCLIMATE");

    // Temperature card
    display.drawRoundRect(
        0, 15, 63, 35, 3,
        SSD1306_WHITE
    );

    drawTemperatureIcon(5, 19);

    display.setTextSize(1);
    display.setCursor(20, 20);
    display.print("TEMP");

    drawCardValue(temperature, 0, "C");

    // Humidity card
    display.drawRoundRect(
        65, 15, 63, 35, 3,
        SSD1306_WHITE
    );

    drawHumidityIcon(70, 19);

    display.setTextSize(1);
    display.setCursor(85, 20);
    display.print("HUM");

    drawCardValue(humidity, 65, "%");

    // Status
    display.setTextSize(1);
    display.setCursor(2, 55);
    display.print(getClimateStatus());
}

// ==================================================
// STATISTICS CARD
// ==================================================

void drawStatCard(
    int x,
    const char* label,
    float value,
    bool hasData
) {
    constexpr int CARD_WIDTH = 42;

    display.drawRoundRect(
        x, 35,
        CARD_WIDTH, 18,
        2, SSD1306_WHITE
    );

    display.setTextSize(1);

    int labelX =
        x + (CARD_WIDTH - strlen(label) * 6) / 2;

    display.setCursor(labelX, 37);
    display.print(label);

    char buffer[16];

    if (hasData) {
        snprintf(
            buffer,
            sizeof(buffer),
            "%.1f",
            value
        );
    } else {
        snprintf(buffer, sizeof(buffer), "--");
    }

    int valueX =
        x + (CARD_WIDTH - strlen(buffer) * 6) / 2;

    display.setCursor(valueX, 45);
    display.print(buffer);
}

// ==================================================
// PAGE 2: TEMPERATURE STATISTICS
// ==================================================

void drawTemperaturePage() {
    drawHeader("TEMPERATURE");

    char buffer[20];

    if (sensorOK) {
        snprintf(
            buffer,
            sizeof(buffer),
            "%.1f C",
            temperature
        );
    } else {
        snprintf(buffer, sizeof(buffer), "-- C");
    }

    drawCenteredText(buffer, 15, 2);

    bool hasData = temperatureStats.count > 0;

    drawStatCard(
        0, "MIN",
        temperatureStats.minimum,
        hasData
    );

    drawStatCard(
        43, "AVG",
        temperatureStats.average(),
        hasData
    );

    drawStatCard(
        86, "MAX",
        temperatureStats.maximum,
        hasData
    );

    display.setTextSize(1);
    display.setCursor(2, 55);
    display.print(sensorOK ? "TEMP" : "ERROR");
}

// ==================================================
// PAGE 3: HUMIDITY STATISTICS
// ==================================================

void drawHumidityPage() {
    drawHeader("HUMIDITY");

    char buffer[20];

    if (sensorOK) {
        snprintf(
            buffer,
            sizeof(buffer),
            "%.1f %%",
            humidity
        );
    } else {
        snprintf(buffer, sizeof(buffer), "-- %%");
    }

    drawCenteredText(buffer, 15, 2);

    bool hasData = humidityStats.count > 0;

    drawStatCard(
        0, "MIN",
        humidityStats.minimum,
        hasData
    );

    drawStatCard(
        43, "AVG",
        humidityStats.average(),
        hasData
    );

    drawStatCard(
        86, "MAX",
        humidityStats.maximum,
        hasData
    );

    display.setTextSize(1);
    display.setCursor(2, 55);
    display.print(sensorOK ? "HUM" : "ERROR");
}

// ==================================================
// PAGES 4 AND 5: MEASUREMENT HISTORY
// ==================================================

enum class GraphType {
    TEMPERATURE,
    HUMIDITY
};

float getGraphValue(const Measurement& sample, GraphType type) {
    return type == GraphType::TEMPERATURE
        ? sample.temperature : sample.humidity;
}

void drawHistoryPage(GraphType type) {
    bool isTemperature = type == GraphType::TEMPERATURE;
    drawHeader(isTemperature ? "TEMP HISTORY" : "HUMIDITY HISTORY");

    display.setTextSize(1);
    display.setCursor(2, 14);
    display.print(isTemperature ? "LAST 5 MIN / C" : "LAST 5 MIN / %");

    constexpr int GRAPH_X = 32;
    constexpr int GRAPH_Y = 24;
    constexpr int GRAPH_WIDTH = 94;
    constexpr int GRAPH_HEIGHT = 26;

    constexpr int GRAPH_BOTTOM =
        GRAPH_Y + GRAPH_HEIGHT;

    uint32_t now = millis();

    uint16_t oldestIndex =
        (historyIndex + HISTORY_SIZE - historyCount)
        % HISTORY_SIZE;

    float minValue = 0.0;
    float maxValue = 0.0;

    bool hasData = false;

    // Determine the range of visible measurements
    for (uint16_t i = 0; i < historyCount; i++) {
        uint16_t index =
            (oldestIndex + i) % HISTORY_SIZE;

        const Measurement& sample = history[index];

        if (now - sample.timestamp > HISTORY_DURATION) {
            continue;
        }

        float value = getGraphValue(sample, type);

        if (!hasData) {
            minValue = value;
            maxValue = value;
            hasData = true;
        } else {
            if (value < minValue) minValue = value;
            if (value > maxValue) maxValue = value;
        }
    }

    if (!hasData) {
        drawCenteredText("NO DATA", 34, 1);
        return;
    }

    // Prevent a zero or excessively small scale
    if (maxValue - minValue < 1.0) {
        float center =
            (minValue + maxValue) / 2.0;

        minValue = center - 0.5;
        maxValue = center + 0.5;
    }

    // Keep relative humidity scale within physical limits
    if (!isTemperature) {
        if (minValue < 0.0f) {
            minValue = 0.0f;
            if (maxValue < 1.0f) maxValue = 1.0f;
        }
        if (maxValue > 100.0f) {
            maxValue = 100.0f;
            if (minValue > 99.0f) minValue = 99.0f;
        }
    }

    // Graph axes
    display.drawFastVLine(
        GRAPH_X,
        GRAPH_Y,
        GRAPH_HEIGHT + 1,
        SSD1306_WHITE
    );

    display.drawFastHLine(
        GRAPH_X,
        GRAPH_BOTTOM,
        GRAPH_WIDTH + 1,
        SSD1306_WHITE
    );

    // Scale labels
    display.setCursor(0, GRAPH_Y);
    display.print(maxValue, 1);

    display.setCursor(0, GRAPH_BOTTOM - 7);
    display.print(minValue, 1);

    int previousX = 0;
    int previousY = 0;

    uint32_t previousTimestamp = 0;

    bool hasPreviousPoint = false;

    // Draw measurement history
    for (uint16_t i = 0; i < historyCount; i++) {
        uint16_t index =
            (oldestIndex + i) % HISTORY_SIZE;

        const Measurement& sample = history[index];

        uint32_t age = now - sample.timestamp;

        if (age > HISTORY_DURATION) {
            continue;
        }

        int x = GRAPH_X + GRAPH_WIDTH -
            static_cast<int>(
                static_cast<float>(age) /
                HISTORY_DURATION * GRAPH_WIDTH
            );

        float normalized =
            (getGraphValue(sample, type) - minValue) /
            (maxValue - minValue);

        int y = GRAPH_BOTTOM -
            static_cast<int>(
                normalized * GRAPH_HEIGHT
            );

        y = constrain(y, GRAPH_Y, GRAPH_BOTTOM);

        // Do not connect points across missing samples
        if (
            hasPreviousPoint &&
            sample.timestamp - previousTimestamp
                <= MEASUREMENT_INTERVAL * 2
        ) {
            display.drawLine(
                previousX, previousY,
                x, y,
                SSD1306_WHITE
            );
        } else {
            display.drawPixel(
                x, y,
                SSD1306_WHITE
            );
        }

        previousX = x;
        previousY = y;
        previousTimestamp = sample.timestamp;

        hasPreviousPoint = true;
    }

    // Time labels
    display.setCursor(2, 55);
    display.print("-5m");

    display.setCursor(65, 55);
    display.print("NOW");
}

// ==================================================
// PAGE 6: DEVICE INFORMATION
// ==================================================

void drawDeviceInfoPage() {
    drawHeader("DEVICE INFO");

    display.setTextSize(1);

    display.setCursor(2, 15);
    display.print("FW: ");
    display.print(FIRMWARE_VERSION);

    display.setCursor(2, 25);
    display.print("SHT41: ");
    display.print(sensorOK ? "OK" : "ERROR");

    display.setCursor(2, 35);
    display.print("SAMPLE: ");
    display.print(MEASUREMENT_INTERVAL / 1000);
    display.print(" SEC");

    uint32_t uptime = millis() / 1000;

    uint32_t hours = uptime / 3600;
    uint32_t minutes = (uptime / 60) % 60;
    uint32_t seconds = uptime % 60;

    char uptimeBuffer[24];

    snprintf(
        uptimeBuffer,
        sizeof(uptimeBuffer),
        "UP: %02lu:%02lu:%02lu",
        static_cast<unsigned long>(hours),
        static_cast<unsigned long>(minutes),
        static_cast<unsigned long>(seconds)
    );

    display.setCursor(2, 45);
    display.print(uptimeBuffer);
}

// ==================================================
// DISPLAY CONTROL
// ==================================================

void updateDisplay() {
    if (!displayEnabled) {
        return;
    }

    display.clearDisplay();
    display.setTextWrap(false);
    display.setTextColor(SSD1306_WHITE);
    display.setTextSize(1);

    if (resetMessageActive) {
        drawHeader("STATISTICS");

        drawCenteredText("RESET", 20, 2);
        drawCenteredText("Data cleared", 43, 1);

        display.display();
        return;
    }

    switch (currentPage) {
        case 0:
            drawDashboard();
            break;

        case 1:
            drawTemperaturePage();
            break;

        case 2:
            drawHumidityPage();
            break;

        case 3:
            drawHistoryPage(GraphType::TEMPERATURE);
            break;

        case 4:
            drawHistoryPage(GraphType::HUMIDITY);
            break;

        case 5:
            drawDeviceInfoPage();
            break;
    }

    drawPageIndicator(currentPage);

    display.display();
}

void setDisplayEnabled(bool enabled) {
    displayEnabled = enabled;

    if (displayEnabled) {
        display.ssd1306_command(SSD1306_DISPLAYON);

        updateDisplay();

        Serial.println("Display ON");
    } else {
        display.ssd1306_command(SSD1306_DISPLAYOFF);

        Serial.println("Display OFF");
    }
}

// ==================================================
// BUTTON ACTIONS
// ==================================================

void onShortPress() {
    Serial.println("SHORT PRESS");

    if (!displayEnabled) {
        setDisplayEnabled(true);
        return;
    }

    resetMessageActive = false;

    currentPage =
        (currentPage + 1) % PAGE_COUNT;

    Serial.printf(
        "Page: %u\n",
        currentPage + 1
    );

    updateDisplay();
}

void onDoublePress() {
    Serial.println("DOUBLE PRESS");

    setDisplayEnabled(!displayEnabled);
}

void onLongPress() {
    Serial.println("LONG PRESS");

    resetStatistics();

    resetMessageActive = true;
    resetMessageTime = millis();

    if (!displayEnabled) {
        setDisplayEnabled(true);
    } else {
        updateDisplay();
    }
}

// ==================================================
// BUTTON HANDLER
// ==================================================

void handleButton() {
    uint32_t now = millis();

    bool rawState = digitalRead(BUTTON_PIN);

    // Debounce
    if (rawState != lastRawState) {
        lastDebounceTime = now;
        lastRawState = rawState;
    }

    // Process stable state changes
    if (
        now - lastDebounceTime >= DEBOUNCE_TIME &&
        rawState != stableState
    ) {
        stableState = rawState;

        // Button pressed
        if (stableState == LOW) {
            // Complete an expired single click
            if (
                clickCount == 1 &&
                now - lastReleaseTime >= DOUBLE_CLICK_TIME
            ) {
                clickCount = 0;
                onShortPress();
            }

            pressStartTime = now;
            longPressHandled = false;
        }

        // Button released
        else {
            if (!longPressHandled) {
                clickCount++;
                lastReleaseTime = now;

                if (clickCount == 2) {
                    clickCount = 0;
                    onDoublePress();
                }
            }
        }
    }

    // Long press
    if (
        stableState == LOW &&
        !longPressHandled &&
        now - pressStartTime >= LONG_PRESS_TIME
    ) {
        longPressHandled = true;
        clickCount = 0;

        onLongPress();
    }

    // Short press
    if (
        stableState == HIGH &&
        rawState == HIGH &&
        clickCount == 1 &&
        now - lastReleaseTime >= DOUBLE_CLICK_TIME
    ) {
        clickCount = 0;

        onShortPress();
    }
}

// ==================================================
// STARTUP SCREEN
// ==================================================

void drawStartupScreen() {
    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);
    display.setTextWrap(false);

    drawHeader("MICROCLIMATE");

    drawCenteredText("STARTING", 22, 2);
    drawCenteredText(FIRMWARE_VERSION, 45, 1);

    display.display();
}

// ==================================================
// SETUP
// ==================================================

void setup() {
    Serial.begin(115200);

    // Initialize RGB LED
    pinMode(RED_PIN, OUTPUT);
    pinMode(GREEN_PIN, OUTPUT);
    pinMode(BLUE_PIN, OUTPUT);

    // Blue during startup
    setColor(false, false, true);

    // Initialize button
    pinMode(BUTTON_PIN, INPUT_PULLUP);
    pinMode(ALARM_BUTTON_PIN, INPUT_PULLUP);

    // Initialize buzzer
    pinMode(BUZZER_PIN, OUTPUT);
    digitalWrite(BUZZER_PIN, HIGH);

    // Initialize I2C
    Wire.begin(SDA_PIN, SCL_PIN);

    // Initialize OLED
    if (!display.begin(
        SSD1306_SWITCHCAPVCC,
        OLED_ADDRESS
    )) {
        Serial.println(
            "OLED initialization failed"
        );

        setColor(true, false, true);

        while (true) {
            delay(1000);
        }
    }

    drawStartupScreen();

    // Initialize sensor
    initializeSensor();

    Serial.println("==========================");
    Serial.println("Microclimate Monitor");
    Serial.println(FIRMWARE_VERSION);
    Serial.println("==========================");

    // Startup screen duration
    delay(1000);

    // First measurement
    readSensor();
    updateBuzzer();

    lastMeasurement = millis();

    updateDisplay();
}

// ==================================================
// MAIN LOOP
// ==================================================

void loop() {
    // Process button continuously
    handleButton();
    handleAlarmButton();

    // Process melody continuously
    updateMelody();

    uint32_t now = millis();

    // Hide statistics reset notification
    if (
        resetMessageActive &&
        now - resetMessageTime >= 1500
    ) {
        resetMessageActive = false;

        updateDisplay();
    }

    // Periodic measurements
    if (
        now - lastMeasurement >= MEASUREMENT_INTERVAL
    ) {
        lastMeasurement = now;

        readSensor();
        updateBuzzer();

        updateDisplay();
    }
}
