#include <Arduino.h>

#include "config.h"
#include "buttons.h"
#include "display.h"
#include "measurements.h"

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