#pragma once

#include <Arduino.h>
#include "config.h"

// ==================================================
// STATISTICS
// ==================================================

struct Statistics {
    float minimum = 0.0;
    float maximum = 0.0;
    double sum = 0.0;
    uint32_t count = 0;

    void add(float value);
    float average() const;
    void reset();
};

extern Statistics temperatureStats;
extern Statistics humidityStats;
extern Statistics co2Stats;

// ==================================================
// MEASUREMENT HISTORY
// ==================================================

struct Measurement {
    float temperature;
    float humidity;
    uint32_t timestamp;
};

extern Measurement history[HISTORY_SIZE];

extern uint16_t historyIndex;
extern uint16_t historyCount;

// ==================================================
// CO2 MEASUREMENT HISTORY
// ==================================================

constexpr uint16_t CO2_HISTORY_SIZE =
    HISTORY_DURATION / CO2_MEASUREMENT_INTERVAL + 1;

struct CO2Measurement {
    uint16_t co2;
    uint32_t timestamp;
};

extern CO2Measurement co2History[CO2_HISTORY_SIZE];

extern uint16_t co2HistoryIndex;
extern uint16_t co2HistoryCount;

// ==================================================
// FUNCTIONS
// ==================================================

void addHistory();
void addCO2History();
void resetStatistics();