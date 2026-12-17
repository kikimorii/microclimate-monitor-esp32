#include <Arduino.h>
#include <Wire.h>
#include <SensirionI2cScd4x.h>

#include "scd41.h"
#include "config.h"
#include "measurements.h"
#include "events.h"

// ==================================================
// SCD41 SENSOR DEVICE
// ==================================================

static SensirionI2cScd4x scd41;

// ==================================================
// SCD41 SENSOR STATE
// ==================================================

uint16_t co2 = 0;
bool co2SensorOK = false;

static bool scd41Initialized = false;
static bool scd41ErrorActive = false;

static unsigned long lastPollTime = 0;
static unsigned long lastRetryTime = 0;
static unsigned long lastMeasurementTime = 0;

// ==================================================
// SCD41 ERROR HANDLING
// ==================================================

static void handleSCD41Error(
    const char* message,
    int16_t error
) {
    co2SensorOK = false;
    scd41Initialized = false;
    lastRetryTime = millis();

    Serial.printf(
        "[SCD41] %s. Error: %d\n",
        message,
        error
    );

    // Register the error only once
    if (!scd41ErrorActive) {
        scd41ErrorActive = true;

        registerEvent(
            EventType::SCD41_ERROR,
            true
        );
    }
}

static void handleSCD41Recovery() {
    if (scd41ErrorActive) {
        scd41ErrorActive = false;

        Serial.println("[SCD41] Operation restored");

        registerEvent(
            EventType::SCD41_RECOVERED,
            true
        );
    }
}

// ==================================================
// SCD41 SENSOR INITIALIZATION
// ==================================================

bool initializeSCD41() {
    co2SensorOK = false;
    scd41Initialized = false;
    lastRetryTime = millis();

    scd41.begin(Wire, SCD41_ADDRESS);

    int16_t error = scd41.stopPeriodicMeasurement();

    if (error != 0) {
        handleSCD41Error("Failed to stop measurement", error);
        return false;
    }

    error = scd41.reinit();

    if (error != 0) {
        handleSCD41Error("Initialization failed", error);
        return false;
    }

    error = scd41.startPeriodicMeasurement();

    if (error != 0) {
        handleSCD41Error("Failed to start measurement", error);
        return false;
    }

    scd41Initialized = true;
    lastPollTime = millis();
    lastMeasurementTime = millis();

    Serial.println("[SCD41] Initialized");
    Serial.println("[SCD41] Periodic measurement started");

    return true;
}

// ==================================================
// SCD41 SENSOR UPDATE
// ==================================================

bool updateSCD41() {
    unsigned long currentTime = millis();

    // Retry initialization if the sensor is unavailable
    if (!scd41Initialized) {
        if (currentTime - lastRetryTime >= CO2_RETRY_INTERVAL) {
            Serial.println("[SCD41] Retrying initialization");
            initializeSCD41();
        }

        return false;
    }

    // Check measurement timeout
    if (currentTime - lastMeasurementTime >= CO2_DATA_TIMEOUT) {
        handleSCD41Error("Measurement timeout", 0);
        return false;
    }

    // Limit data readiness polling
    if (currentTime - lastPollTime < CO2_POLL_INTERVAL) {
        return false;
    }

    lastPollTime = currentTime;

    // Check whether a new measurement is available
    bool dataReady = false;

    int16_t error = scd41.getDataReadyStatus(dataReady);

    if (error != 0) {
        handleSCD41Error("Data readiness check failed", error);
        return false;
    }

    if (!dataReady) {
        return false;
    }

    // Read sensor measurements
    uint16_t newCO2 = 0;
    float sensorTemperature = 0.0;
    float sensorHumidity = 0.0;

    error = scd41.readMeasurement(
        newCO2,
        sensorTemperature,
        sensorHumidity
    );

    if (error != 0) {
        handleSCD41Error("Measurement failed", error);
        return false;
    }

    // Validate measurement
    if (newCO2 == 0) {
        Serial.println("[SCD41] Invalid CO2 measurement");
        return false;
    }

    // Update sensor state
    co2 = newCO2;
    co2SensorOK = true;
    lastMeasurementTime = millis();

    // Register recovery after a valid measurement
    handleSCD41Recovery();

    // Update CO2 statistics and history
    co2Stats.add(co2);
    addCO2History();

    Serial.printf(
        "[SCD41] CO2: %u ppm\n",
        static_cast<unsigned int>(co2)
    );

    return true;
}