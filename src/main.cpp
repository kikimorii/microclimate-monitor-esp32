#include <Arduino.h>
#include <Wire.h>

#include "config.h"
#include "climate.h"
#include "sensor.h"
#include "display.h"
#include "buttons.h"
#include "alarm.h"
#include "network_manager.h"
#include "web_portal.h"
#include "cloud.h"
#include "events.h"

// ==================================================
// MEASUREMENT TIMING
// ==================================================

static uint32_t lastMeasurement = 0;

// ==================================================
// SETUP
// ==================================================

void setup() {
    Serial.begin(115200);

    // Initialize event module
    if (initializeEvents()) {
        registerEvent(EventType::DEVICE_STARTED);
    } else {
        Serial.println("[EVENTS] Initialization failed");
    }

    // Initialize hardware
    initializeClimate();
    initializeButton();
    initializeAlarm();

    // Initialize I2C
    Wire.begin(SDA_PIN, SCL_PIN);

    // Initialize OLED display
    if (!initializeDisplay()) {
        Serial.println("OLED initialization failed");

        setColor(true, false, true);

        while (true) {
            delay(1000);
        }
    }

    // Display startup screen
    drawStartupScreen();

    // Initialize climate sensor
    initializeSensor();

    // Print firmware information
    Serial.println("==========================");
    Serial.println("Microclimate Monitor");
    Serial.println(FIRMWARE_VERSION);
    Serial.println("==========================");

    delay(1000);

    // Perform initial measurement
    readSensor();
    updateBuzzer();

    lastMeasurement = millis();

    updateDisplay();

    // Initialize network modules
    initializeNetwork();
    initializeWebPortal();

    // Start web portal if setup mode is active
    updateWebPortal();

    // Initialize cloud module
    initializeCloud();
}

// ==================================================
// MAIN LOOP
// ==================================================

void loop() {
    // Handle user input
    handleButton();

    // Handle alarm and melody
    handleAlarm();

    // Update network connection
    updateNetwork();

    // Process web portal requests
    updateWebPortal();

    // Get current time
    uint32_t now = millis();

    // Update display notifications
    updateDisplayNotification(now);

    // Perform periodic measurements
    if (now - lastMeasurement >= MEASUREMENT_INTERVAL) {
        lastMeasurement = now;

        readSensor();

        updateBuzzer();

        updateDisplay();
    }

    // Update cloud transmission
    updateCloud();
}