#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <math.h>

#include "config.h"
#include "display.h"
#include "sensor.h"
#include "scd41.h"
#include "measurements.h"
#include "climate.h"
#include "network_manager.h"

// ==================================================
// DISPLAY DEVICE
// ==================================================

static Adafruit_SSD1306 display(
    SCREEN_WIDTH,
    SCREEN_HEIGHT,
    &Wire,
    -1
);

// ==================================================
// DISPLAY STATE
// ==================================================

bool displayEnabled = true;

uint8_t currentPage = 0;

bool resetMessageActive = false;
uint32_t resetMessageTime = 0;

// ==================================================
// DISPLAY INITIALIZATION
// ==================================================

bool initializeDisplay() {
    return display.begin(
        SSD1306_SWITCHCAPVCC,
        OLED_ADDRESS
    );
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
        int x = SCREEN_WIDTH - 3 -
            (PAGE_COUNT - 1 - i) * 5;

        if (i == page) {
            display.fillCircle(
                x, 58, 2, SSD1306_WHITE
            );
        } else {
            display.drawCircle(
                x, 58, 1, SSD1306_WHITE
            );
        }
    }
}

// ==================================================
// PAGE 1: MAIN DASHBOARD
// ==================================================

static void drawWiFiIndicator() {
    constexpr int x = 119;
    constexpr uint16_t color = SSD1306_BLACK;
    NetworkState state = getNetworkState();

    if (state == NetworkState::Connecting && (millis() / 500) % 2) {
        return;
    }

    if (isAccessPointActive() && !isNetworkConnected() &&
        state != NetworkState::Connecting && state != NetworkState::Error) {
        display.setTextColor(color);
        display.setTextSize(1);
        display.setCursor(115, 2);
        display.print("AP");
        display.setTextColor(SSD1306_WHITE);
        return;
    }

    display.drawLine(x - 6, 4, x - 3, 1, color);
    display.drawFastHLine(x - 3, 1, 7, color);
    display.drawLine(x + 3, 1, x + 6, 4, color);
    display.drawLine(x - 4, 6, x - 2, 4, color);
    display.drawFastHLine(x - 2, 4, 5, color);
    display.drawLine(x + 2, 4, x + 4, 6, color);
    display.drawPixel(x, 8, color);

    if (!isNetworkConnected() && state != NetworkState::Connecting) {
        display.drawLine(x - 6, 0, x + 5, 10, SSD1306_WHITE);
        display.drawLine(x - 5, 0, x + 6, 10, color);
    }
}

void drawDashboard() {
    drawHeader("MICROCLIMATE");
    drawWiFiIndicator();

    char buffer[20];

    // Temperature card
    display.drawRoundRect(
        0, 13, 63, 23, 3,
        SSD1306_WHITE
    );

    display.setTextSize(1);
    display.setCursor(5, 16);
    display.print("TEMP");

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

    display.setCursor(5, 26);
    display.print(buffer);

    // Humidity card
    display.drawRoundRect(
        65, 13, 63, 23, 3,
        SSD1306_WHITE
    );

    display.setCursor(70, 16);
    display.print("HUM");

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

    display.setCursor(70, 26);
    display.print(buffer);

    // CO2 card
    display.drawRoundRect(
        0, 38, 128, 14, 3,
        SSD1306_WHITE
    );

    display.setCursor(5, 42);
    display.print("CO2");

    if (co2SensorOK) {
        snprintf(
            buffer,
            sizeof(buffer),
            "%u ppm",
            static_cast<unsigned int>(co2)
        );
    } else {
        snprintf(buffer, sizeof(buffer), "-- ppm");
    }

    int valueX = SCREEN_WIDTH - 5 - strlen(buffer) * 6;

    display.setCursor(valueX, 42);
    display.print(buffer);

    // Climate status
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
    bool hasData,
    uint8_t decimals = 1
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
            "%.*f",
            static_cast<int>(decimals),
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
// CO2 STATISTICS PAGE
// ==================================================

void drawCO2Page() {
    drawHeader("CO2 STATISTICS");

    char buffer[20];

    if (co2SensorOK) {
        snprintf(
            buffer,
            sizeof(buffer),
            "%u ppm",
            static_cast<unsigned int>(co2)
        );
    } else {
        snprintf(buffer, sizeof(buffer), "-- ppm");
    }

    drawCenteredText(buffer, 15, 2);

    bool hasData = co2Stats.count > 0;

    drawStatCard(
        0, "MIN",
        co2Stats.minimum,
        hasData,
        0
    );

    drawStatCard(
        43, "AVG",
        co2Stats.average(),
        hasData,
        0
    );

    drawStatCard(
        86, "MAX",
        co2Stats.maximum,
        hasData,
        0
    );

    display.setTextSize(1);
    display.setCursor(2, 55);
    display.print(co2SensorOK ? "CO2" : "ERROR");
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
// CO2 HISTORY PAGE
// ==================================================

void drawCO2HistoryPage() {
    drawHeader("CO2 HISTORY");

    display.setTextSize(1);
    display.setCursor(2, 14);
    display.print("LAST 5 MIN / ppm");

    constexpr int GRAPH_X = 32;
    constexpr int GRAPH_Y = 24;
    constexpr int GRAPH_WIDTH = 94;
    constexpr int GRAPH_HEIGHT = 26;

    constexpr int GRAPH_BOTTOM =
        GRAPH_Y + GRAPH_HEIGHT;

    uint32_t now = millis();

    uint16_t oldestIndex =
        (co2HistoryIndex + CO2_HISTORY_SIZE - co2HistoryCount)
        % CO2_HISTORY_SIZE;

    float minValue = 0.0;
    float maxValue = 0.0;

    bool hasData = false;

    // Determine the range of visible measurements
    for (uint16_t i = 0; i < co2HistoryCount; i++) {
        uint16_t index =
            (oldestIndex + i) % CO2_HISTORY_SIZE;

        const CO2Measurement& sample = co2History[index];

        if (now - sample.timestamp > HISTORY_DURATION) {
            continue;
        }

        float value = sample.co2;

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

    // Prevent an excessively small graph scale
    if (maxValue - minValue < 100.0f) {
        float center =
            (minValue + maxValue) / 2.0f;

        minValue = center - 50.0f;
        maxValue = center + 50.0f;
    }

    // Prevent negative CO2 scale values
    if (minValue < 0.0f) {
        minValue = 0.0f;

        if (maxValue < 100.0f) {
            maxValue = 100.0f;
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
    display.print(maxValue, 0);

    display.setCursor(0, GRAPH_BOTTOM - 7);
    display.print(minValue, 0);

    int previousX = 0;
    int previousY = 0;

    uint32_t previousTimestamp = 0;

    bool hasPreviousPoint = false;

    // Draw CO2 measurement history
    for (uint16_t i = 0; i < co2HistoryCount; i++) {
        uint16_t index =
            (oldestIndex + i) % CO2_HISTORY_SIZE;

        const CO2Measurement& sample = co2History[index];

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
            (sample.co2 - minValue) /
            (maxValue - minValue);

        int y = GRAPH_BOTTOM -
            static_cast<int>(
                normalized * GRAPH_HEIGHT
            );

        y = constrain(y, GRAPH_Y, GRAPH_BOTTOM);

        // Do not connect points across long measurement gaps
        if (
            hasPreviousPoint &&
            sample.timestamp - previousTimestamp
                <= CO2_MEASUREMENT_INTERVAL * 2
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

    display.setCursor(2, 12);
    display.print("FW:");
    display.print(FIRMWARE_VERSION);
    display.print(" SHT:");
    display.print(sensorOK ? "OK" : "ERR");

    display.setCursor(2, 20);
    display.print("WiFi:");
    display.print(getNetworkStatus());

    display.setCursor(2, 28);
    display.print("IP:");
    display.print(isNetworkConnected() ? getNetworkIP() : getAccessPointIP());

    display.setCursor(2, 36);
    if (isNetworkConnected()) {
        display.print("RSSI:");
        display.print(getNetworkRSSI());
        display.print(" dBm");
    } else if (isAccessPointActive()) {
        display.print(WIFI_AP_SSID);
    } else {
        display.print("No network");
    }

    display.setCursor(2, 44);
    display.print("SCD41:");
    display.print(co2SensorOK ? "OK" : "ERR");

    uint32_t uptime = millis() / 1000;

    uint32_t hours = uptime / 3600;
    uint32_t minutes = (uptime / 60) % 60;
    uint32_t seconds = uptime % 60;

    char uptimeBuffer[24];

    snprintf(
        uptimeBuffer,
        sizeof(uptimeBuffer),
        "UP:%02lu:%02lu:%02lu",
        static_cast<unsigned long>(hours),
        static_cast<unsigned long>(minutes),
        static_cast<unsigned long>(seconds)
    );

    display.setCursor(2, 55);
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
            drawCO2Page();
            break;

        case 4:
            drawHistoryPage(GraphType::TEMPERATURE);
            break;

        case 5:
            drawHistoryPage(GraphType::HUMIDITY);
            break;

        case 6:
            drawCO2HistoryPage();
            break;

        case 7:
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
// DISPLAY NOTIFICATION
// ==================================================

void updateDisplayNotification(uint32_t now) {
    if (
        resetMessageActive &&
        now - resetMessageTime >= 1500
    ) {
        resetMessageActive = false;

        updateDisplay();
    }

    static uint32_t lastNetworkRefresh = 0;
    if (displayEnabled && !resetMessageActive &&
        (currentPage == 0 || currentPage == PAGE_COUNT - 1) &&
        now - lastNetworkRefresh >= 500) {
        lastNetworkRefresh = now;
        updateDisplay();
    }
}