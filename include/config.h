#pragma once

#include <Arduino.h>

// ==================================================
// CONFIGURATION
// ==================================================

// I2C
constexpr uint8_t SDA_PIN = 21;
constexpr uint8_t SCL_PIN = 22;

// OLED
constexpr uint8_t SCREEN_WIDTH = 128;
constexpr uint8_t SCREEN_HEIGHT = 64;
constexpr uint8_t OLED_ADDRESS = 0x3C;
constexpr uint8_t PAGE_COUNT = 6;

// RGB LED
constexpr uint8_t RED_PIN = 25;
constexpr uint8_t GREEN_PIN = 26;
constexpr uint8_t BLUE_PIN = 27;

// Buzzer
constexpr uint8_t BUZZER_PIN = 33;

// Button
constexpr uint8_t BUTTON_PIN = 32;
constexpr uint8_t ALARM_BUTTON_PIN = 14;
constexpr uint32_t DEBOUNCE_TIME = 30;
constexpr uint32_t DOUBLE_CLICK_TIME = 350;
constexpr uint32_t LONG_PRESS_TIME = 3000;

// Measurement settings
constexpr uint32_t MEASUREMENT_INTERVAL = 2000;
constexpr uint32_t HISTORY_DURATION = 300000;
constexpr uint16_t HISTORY_SIZE =
    HISTORY_DURATION / MEASUREMENT_INTERVAL + 1;

// Climate thresholds
constexpr float TEMP_NORMAL_MIN = 20.0;
constexpr float TEMP_NORMAL_MAX = 24.0;
constexpr float TEMP_CRITICAL_MIN = 18.0;
constexpr float TEMP_CRITICAL_MAX = 27.0;

constexpr float HUM_NORMAL_MIN = 40.0;
constexpr float HUM_NORMAL_MAX = 60.0;
constexpr float HUM_CRITICAL_MIN = 30.0;
constexpr float HUM_CRITICAL_MAX = 70.0;

// Firmware
constexpr char FIRMWARE_VERSION[] = "v0.1.3";