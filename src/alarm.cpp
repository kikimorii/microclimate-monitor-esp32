#include <Arduino.h>

#include "config.h"
#include "alarm.h"
#include "sensor.h"
#include "climate.h"
#include "melody.h"

// ==================================================
// ALARM STATE
// ==================================================

static bool wasCritical = false;
static bool alarmAcknowledged = false;

static bool alarmLastRawState = HIGH;
static bool alarmStableState = HIGH;

static uint32_t alarmLastDebounceTime = 0;

// ==================================================
// ALARM INITIALIZATION
// ==================================================

void initializeAlarm() {
    // Initialize alarm acknowledgment button
    pinMode(ALARM_BUTTON_PIN, INPUT_PULLUP);

    // Initialize buzzer
    pinMode(BUZZER_PIN, OUTPUT);
    digitalWrite(BUZZER_PIN, HIGH);
}

// ==================================================
// BUZZER CONTROL
// ==================================================

void updateBuzzer() {
    // An invalid measurement does not clear an existing alarm.
    if (!sensorOK) {
        return;
    }

    bool isCritical =
        strcmp(getClimateStatus(), "CRITICAL") == 0;

    if (!isCritical) {
        if (wasCritical) {
            stopMelody();
            Serial.println("Critical climate alarm cleared");
        }

        alarmAcknowledged = false;

    } else if (!wasCritical) {
        alarmAcknowledged = false;

        startMelody(BUZZER_PIN);

        Serial.println("Critical climate alarm");
    }

    wasCritical = isCritical;
}

// ==================================================
// ALARM BUTTON HANDLER
// ==================================================

static void handleAlarmButton() {
    uint32_t now = millis();

    bool rawState = digitalRead(ALARM_BUTTON_PIN);

    if (rawState != alarmLastRawState) {
        alarmLastRawState = rawState;
        alarmLastDebounceTime = now;
    }

    if (
        now - alarmLastDebounceTime >= DEBOUNCE_TIME &&
        rawState != alarmStableState
    ) {
        alarmStableState = rawState;

        if (
            alarmStableState == LOW &&
            wasCritical &&
            !alarmAcknowledged
        ) {
            alarmAcknowledged = true;

            stopMelody();

            Serial.println(
                "Critical climate alarm acknowledged"
            );
        }
    }
}

// ==================================================
// ALARM HANDLER
// ==================================================

void handleAlarm() {
    handleAlarmButton();
    updateMelody();
}