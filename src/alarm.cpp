#include <Arduino.h>

#include "config.h"
#include "alarm.h"
#include "buttons.h"
#include "sensor.h"
#include "scd41.h"
#include "climate.h"
#include "melody.h"
#include "events.h"

// ==================================================
// ALARM STATE
// ==================================================

static bool wasCritical = false;
static bool alarmAcknowledged = false;

static bool alarmLastRawState = HIGH;
static bool alarmStableState = HIGH;

static uint32_t alarmLastDebounceTime = 0;
static bool alarmPressPending = false;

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
    const char* status = getClimateStatus();

    bool isCritical =
        strcmp(status, "CRITICAL") == 0;

    // Invalid measurements must not clear an existing alarm.
    if (!isCritical && (!sensorOK || !co2SensorOK)) {
        return;
    }

    if (!isCritical) {
        alarmPressPending = false;

        if (wasCritical) {
            stopMelody();

            Serial.println("Critical climate alarm cleared");

            registerEvent(
                EventType::ALARM_CLEARED,
                true
            );
        }

        alarmAcknowledged = false;

    } else if (!wasCritical) {
        alarmPressPending = false;
        alarmAcknowledged = false;

        startMelody(BUZZER_PIN);

        Serial.println("Critical climate alarm");

        registerEvent(
            EventType::CRITICAL_ALARM,
            true
        );
    }

    wasCritical = isCritical;
}

// ==================================================
// ALARM BUTTON HANDLER
// ==================================================

static void handleAlarmButton() {
    uint32_t now = millis();

    bool rawState = digitalRead(ALARM_BUTTON_PIN);

    if (areButtonsSuppressed()) {
        alarmPressPending = false;
        alarmLastRawState = alarmStableState = HIGH;
        alarmLastDebounceTime = now;
        return;
    }

    if (rawState != alarmLastRawState) {
        alarmLastRawState = rawState;
        alarmLastDebounceTime = now;
    }

    if (
        now - alarmLastDebounceTime >= DEBOUNCE_TIME &&
        rawState != alarmStableState
    ) {
        alarmStableState = rawState;

        if (alarmStableState == LOW) {
            alarmPressPending = wasCritical && !alarmAcknowledged;
            return;
        }

        bool acknowledge = alarmPressPending;
        alarmPressPending = false;

        if (acknowledge && wasCritical && !alarmAcknowledged) {
            alarmAcknowledged = true;

            stopMelody();

            Serial.println(
                "Critical climate alarm acknowledged"
            );

            registerEvent(
                EventType::ALARM_ACKNOWLEDGED,
                true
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