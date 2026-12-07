#include <Arduino.h>
#include <Wire.h>

#include "config.h"
#include "climate.h"
#include "sensor.h"
#include "display.h"
#include "buttons.h"
#include "alarm.h"

// ==================================================
// DEVICE STATE
// ==================================================

static uint32_t lastMeasurement = 0;

// ==================================================
// SETUP
// ==================================================

void setup() {
    Serial.begin(115200);

    // Initialize hardware modules
    initializeClimate();
    initializeButton();
    initializeAlarm();

    // Initialize I2C
    Wire.begin(SDA_PIN, SCL_PIN);

    // Initialize OLED
    if (!initializeDisplay()) {
        Serial.println(
            "OLED initialization failed"
        );

        setColor(true, false, true);

        while (true) {
            delay(1000);
        }
    }

    drawStartupScreen();

    // Initialize sensor
    initializeSensor();

    Serial.println("==========================");
    Serial.println("Microclimate Monitor");
    Serial.println(FIRMWARE_VERSION);
    Serial.println("==========================");

    // Startup screen duration
    delay(1000);

    // First measurement
    readSensor();
    updateBuzzer();

    lastMeasurement = millis();

    updateDisplay();
}

// ==================================================
// MAIN LOOP
// ==================================================

void loop() {
    // Process user input
    handleButton();

    // Process alarm
    handleAlarm();

    uint32_t now = millis();

    // Update display notification
    updateDisplayNotification(now);

    // Periodic measurements
    if (
        now - lastMeasurement >= MEASUREMENT_INTERVAL
    ) {
        lastMeasurement = now;

        readSensor();
        updateBuzzer();
        updateDisplay();
    }
}