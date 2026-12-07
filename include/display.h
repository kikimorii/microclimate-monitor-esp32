#pragma once

#include <Arduino.h>

// ==================================================
// DISPLAY STATE
// ==================================================

extern bool displayEnabled;
extern uint8_t currentPage;

extern bool resetMessageActive;
extern uint32_t resetMessageTime;

// ==================================================
// DISPLAY FUNCTIONS
// ==================================================

bool initializeDisplay();

void drawStartupScreen();
void updateDisplay();
void setDisplayEnabled(bool enabled);
void updateDisplayNotification(uint32_t now);