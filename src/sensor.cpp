#include <Arduino.h>
#include <Adafruit_SHT4x.h>
#include <math.h>

#include "sensor.h"
#include "measurements.h"
#include "climate.h"
#include "events.h"

// ==================================================
// SENSOR DEVICE
// ==================================================

static Adafruit_SHT4x sht4;

// ==================================================
// SENSOR STATE
// ==================================================

float temperature = 0.0;
float humidity = 0.0;

static bool sensorInitialized = false;
static bool sensorErrorActive = false;

bool sensorOK = false;

// ==================================================
// SENSOR ERROR HANDLING
// ==================================================

static void handleSensorError() {
    sensorOK = false;

    if (!sensorErrorActive) {
        sensorErrorActive = true;

        registerEvent(
            EventType::SENSOR_ERROR,
            false
        );
    }
}

static void handleSensorRecovery() {
    if (sensorErrorActive) {
        sensorErrorActive = false;

        Serial.println("[SENSOR] Operation restored");

        registerEvent(
            EventType::SENSOR_RECOVERED,
            true
        );
    }
}

// ==================================================
// SENSOR FUNCTIONS
// ==================================================

bool initializeSensor() {
    sensorInitialized = sht4.begin();

    if (!sensorInitialized) {
        Serial.println("SHT41 not found");

        handleSensorError();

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
        sensorInitialized = false;

        Serial.println("Measurement error");

        handleSensorError();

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
        Serial.println("Invalid sensor data");

        handleSensorError();

        updateClimateLED();
        return false;
    }

    temperature = newTemperature;
    humidity = newHumidity;

    sensorOK = true;

    // Register recovery after a valid measurement
    handleSensorRecovery();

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