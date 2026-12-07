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
// FUNCTIONS
// ==================================================

void addHistory();
void resetStatistics();