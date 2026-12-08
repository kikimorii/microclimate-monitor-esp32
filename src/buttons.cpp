#include <Arduino.h>

#include "config.h"
#include "buttons.h"
#include "display.h"
#include "measurements.h"
#include "network_manager.h"

// ==================================================
// BUTTON STATE
// ==================================================

static bool lastRawState = HIGH;
static bool stableState = HIGH;
static bool longPressHandled = false;

static uint32_t lastDebounceTime = 0;
static uint32_t pressStartTime = 0;
static uint32_t lastReleaseTime = 0;

static uint8_t clickCount = 0;

constexpr uint32_t WIFI_SETUP_HOLD_TIME = 5000;
static bool comboActive = false, comboHandled = false;
static bool comboHolding = false, comboReleasing = false;
static bool suppressButtons = false;
static uint32_t comboStart = 0, comboReleaseStart = 0;

bool areButtonsSuppressed() { return suppressButtons; }

static bool handleSetupCombo(uint32_t now, bool mainRaw) {
    bool alarmRaw = digitalRead(ALARM_BUTTON_PIN);
    bool bothPressed = mainRaw == LOW && alarmRaw == LOW;
    if (!comboActive && bothPressed) {
        comboActive = true;
        comboHandled = comboHolding = comboReleasing = false;
    }
    suppressButtons = comboActive;
    if (!comboActive) return false;

    // Cancel individual actions until both buttons are released.
    clickCount = 0;
    lastRawState = stableState = HIGH;
    longPressHandled = false;
    lastDebounceTime = now;
    if (bothPressed) {
        if (!comboHolding) {
            comboHolding = true;
            comboStart = now;
        }
        if (!comboHandled && now - comboStart >= WIFI_SETUP_HOLD_TIME) {
            comboHandled = true;
            Serial.println("[NET] Manual Wi-Fi setup requested");
            if (startAccessPoint()) {
                disconnectNetwork();
                Serial.println("[NET] Manual Wi-Fi setup active");
            } else {
                Serial.println("[NET] Manual Wi-Fi setup failed");
            }
        }
    } else {
        comboHolding = false;
    }
    if (mainRaw == HIGH && alarmRaw == HIGH) {
        if (!comboReleasing) {
            comboReleasing = true;
            comboReleaseStart = now;
        } else if (now - comboReleaseStart >= DEBOUNCE_TIME) {
            comboActive = false;
        }
    } else {
        comboReleasing = false;
    }
    return true;
}

// ==================================================
// BUTTON INITIALIZATION
// ==================================================

void initializeButton() {
    pinMode(BUTTON_PIN, INPUT_PULLUP);
}

// ==================================================
// BUTTON ACTIONS
// ==================================================

static void onShortPress() {
    Serial.println("SHORT PRESS");

    if (!displayEnabled) {
        setDisplayEnabled(true);
        return;
    }

    resetMessageActive = false;

    currentPage =
        (currentPage + 1) % PAGE_COUNT;

    Serial.printf(
        "Page: %u\n",
        currentPage + 1
    );

    updateDisplay();
}

static void onDoublePress() {
    Serial.println("DOUBLE PRESS");

    setDisplayEnabled(!displayEnabled);
}

static void onLongPress() {
    Serial.println("LONG PRESS");

    resetStatistics();

    resetMessageActive = true;
    resetMessageTime = millis();

    if (!displayEnabled) {
        setDisplayEnabled(true);
    } else {
        updateDisplay();
    }
}

// ==================================================
// BUTTON HANDLER
// ==================================================

void handleButton() {
    uint32_t now = millis();

    bool rawState = digitalRead(BUTTON_PIN);

    if (handleSetupCombo(now, rawState)) return;

    // Debounce
    if (rawState != lastRawState) {
        lastDebounceTime = now;
        lastRawState = rawState;
    }

    // Process stable state changes
    if (
        now - lastDebounceTime >= DEBOUNCE_TIME &&
        rawState != stableState
    ) {
        stableState = rawState;

        // Button pressed
        if (stableState == LOW) {
            // Complete an expired single click
            if (
                clickCount == 1 &&
                now - lastReleaseTime >= DOUBLE_CLICK_TIME
            ) {
                clickCount = 0;
                onShortPress();
            }

            pressStartTime = now;
            longPressHandled = false;
        }

        // Button released
        else {
            if (!longPressHandled) {
                clickCount++;
                lastReleaseTime = now;

                if (clickCount == 2) {
                    clickCount = 0;
                    onDoublePress();
                }
            }
        }
    }

    // Long press
    if (
        stableState == LOW &&
        !longPressHandled &&
        now - pressStartTime >= LONG_PRESS_TIME
    ) {
        longPressHandled = true;
        clickCount = 0;

        onLongPress();
    }

    // Short press
    if (
        stableState == HIGH &&
        rawState == HIGH &&
        clickCount == 1 &&
        now - lastReleaseTime >= DOUBLE_CLICK_TIME
    ) {
        clickCount = 0;

        onShortPress();
    }
}
