#pragma once

#include <Arduino.h>

// SCD41 SENSOR STATE

extern uint16_t co2;
extern bool co2SensorOK;

// SCD41 SENSOR FUNCTIONS

bool initializeSCD41();
bool updateSCD41();