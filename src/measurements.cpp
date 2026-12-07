#include "measurements.h"
#include "sensor.h"

// ==================================================
// STATISTICS
// ==================================================

Statistics temperatureStats;
Statistics humidityStats;

void Statistics::add(float value) {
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

float Statistics::average() const {
    return count > 0 ? sum / count : 0.0;
}

void Statistics::reset() {
    minimum = 0.0;
    maximum = 0.0;
    sum = 0.0;
    count = 0;
}

// ==================================================
// MEASUREMENT HISTORY
// ==================================================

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