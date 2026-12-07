#include <Arduino.h>
#include <Adafruit_SHT4x.h>
#include <math.h>

#include "sensor.h"
#include "measurements.h"
#include "climate.h"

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
bool sensorOK = false;

// ==================================================
// SENSOR FUNCTIONS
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