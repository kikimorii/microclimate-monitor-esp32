#pragma once

// ==================================================
// RGB LED CONTROL
// ==================================================

void setColor(bool red, bool green, bool blue);

// ==================================================
// CLIMATE ANALYSIS
// ==================================================

const char* getClimateStatus();

void updateClimateLED();

void initializeClimate();