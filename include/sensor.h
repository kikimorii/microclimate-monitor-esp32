#pragma once

// ==================================================
// SENSOR STATE
// ==================================================

extern float temperature;
extern float humidity;

extern bool sensorOK;

// ==================================================
// SENSOR FUNCTIONS
// ==================================================

bool initializeSensor();
bool readSensor();