#include "climate.h"
#include "config.h"
#include "sensor.h"
#include "scd41.h"

// ==================================================
// CO2 CLIMATE STATE
// ==================================================

enum class CO2State : uint8_t {
    NORMAL,
    ELEVATED,
    CRITICAL
};

static CO2State co2State = CO2State::NORMAL;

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
// CO2 ANALYSIS
// ==================================================

static void updateCO2State() {
    if (!co2SensorOK) {
        co2State = CO2State::NORMAL;
        return;
    }

    // Critical concentration
    if (co2 > CO2_CRITICAL_MAX) {
        co2State = CO2State::CRITICAL;
        return;
    }

    // Critical state hysteresis
    if (
        co2State == CO2State::CRITICAL &&
        co2 > CO2_CRITICAL_MAX - CO2_HYSTERESIS
    ) {
        return;
    }

    // ELEVATED concentration
    if (co2 > CO2_NORMAL_MAX) {
        co2State = CO2State::ELEVATED;
        return;
    }

    // ELEVATED state hysteresis
    if (
        co2State != CO2State::NORMAL &&
        co2 > CO2_NORMAL_MAX - CO2_HYSTERESIS
    ) {
        co2State = CO2State::ELEVATED;
        return;
    }

    co2State = CO2State::NORMAL;
}

// ==================================================
// CLIMATE ANALYSIS
// ==================================================

const char* getClimateStatus() {
    updateCO2State();

    // Check critical temperature and humidity
    if (
        sensorOK &&
        (
            temperature < TEMP_CRITICAL_MIN ||
            temperature > TEMP_CRITICAL_MAX ||
            humidity < HUM_CRITICAL_MIN ||
            humidity > HUM_CRITICAL_MAX
        )
    ) {
        return "CRITICAL";
    }

    // Check critical CO2 concentration
    if (
        co2SensorOK &&
        co2State == CO2State::CRITICAL
    ) {
        return "CRITICAL";
    }

    // Check sensor availability
    if (!sensorOK || !co2SensorOK) {
        return "ERROR";
    }

    // Check elevated CO2 concentration
    if (co2State == CO2State::ELEVATED) {
        return "ELEVATED_CO2";
    }

    // Check temperature
    if (temperature < TEMP_NORMAL_MIN) {
        return "COLD";
    }

    if (temperature > TEMP_NORMAL_MAX) {
        return "WARM";
    }

    // Check humidity
    if (humidity < HUM_NORMAL_MIN) {
        return "DRY";
    }

    if (humidity > HUM_NORMAL_MAX) {
        return "HUMID";
    }

    return "NORMAL";
}

// ==================================================
// CLIMATE LED INDICATION
// ==================================================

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