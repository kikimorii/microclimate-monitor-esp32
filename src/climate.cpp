#include "climate.h"
#include "config.h"
#include "sensor.h"

// ==================================================
// CLIMATE INITIALIZATION
// ==================================================

void initializeClimate() {
    pinMode(RED_PIN, OUTPUT);
    pinMode(GREEN_PIN, OUTPUT);
    pinMode(BLUE_PIN, OUTPUT);

    // Blue during startup
    setColor(false, false, true);
}

// ==================================================
// RGB LED CONTROL
// ==================================================

void setColor(bool red, bool green, bool blue) {
    digitalWrite(RED_PIN, red ? HIGH : LOW);
    digitalWrite(GREEN_PIN, green ? HIGH : LOW);
    digitalWrite(BLUE_PIN, blue ? HIGH : LOW);
}

// ==================================================
// CLIMATE ANALYSIS
// ==================================================

const char* getClimateStatus() {
    if (!sensorOK) {
        return "ERROR";
    }

    if (
        temperature < TEMP_CRITICAL_MIN ||
        temperature > TEMP_CRITICAL_MAX ||
        humidity < HUM_CRITICAL_MIN ||
        humidity > HUM_CRITICAL_MAX
    ) {
        return "CRITICAL";
    }

    if (temperature < TEMP_NORMAL_MIN) {
        return "COLD";
    }

    if (temperature > TEMP_NORMAL_MAX) {
        return "WARM";
    }

    if (humidity < HUM_NORMAL_MIN) {
        return "DRY";
    }

    if (humidity > HUM_NORMAL_MAX) {
        return "HUMID";
    }

    return "NORMAL";
}

void updateClimateLED() {
    const char* status = getClimateStatus();

    if (strcmp(status, "ERROR") == 0) {
        // Purple
        setColor(true, false, true);

    } else if (strcmp(status, "CRITICAL") == 0) {
        // Red
        setColor(true, false, false);

    } else if (strcmp(status, "NORMAL") == 0) {
        // Green
        setColor(false, true, false);

    } else {
        // Yellow
        setColor(true, true, false);
    }
}