#include "measurements.h"
#include "sensor.h"
#include "scd41.h"

// ==================================================
// STATISTICS
// ==================================================

Statistics temperatureStats;
Statistics humidityStats;
Statistics co2Stats;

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

// ==================================================
// CO2 MEASUREMENT HISTORY
// ==================================================

CO2Measurement co2History[CO2_HISTORY_SIZE];

uint16_t co2HistoryIndex = 0;
uint16_t co2HistoryCount = 0;

void addCO2History() {
    if (!co2SensorOK) {
        return;
    }

    co2History[co2HistoryIndex] = {
        co2,
        millis()
    };

    co2HistoryIndex =
        (co2HistoryIndex + 1) % CO2_HISTORY_SIZE;

    if (co2HistoryCount < CO2_HISTORY_SIZE) {
        co2HistoryCount++;
    }
}

// ==================================================
// STATISTICS RESET
// ==================================================

void resetStatistics() {
    temperatureStats.reset();
    humidityStats.reset();
    co2Stats.reset();

    historyIndex = 0;
    historyCount = 0;

    co2HistoryIndex = 0;
    co2HistoryCount = 0;

    // Start with the current valid SHT41 measurement
    if (sensorOK) {
        temperatureStats.add(temperature);
        humidityStats.add(humidity);
        addHistory();
    }

    // Start with the current valid SCD41 measurement
    if (co2SensorOK) {
        co2Stats.add(co2);
        addCO2History();
    }

    Serial.println("Statistics reset");
}