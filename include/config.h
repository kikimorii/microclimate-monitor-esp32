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
constexpr uint8_t PAGE_COUNT = 8;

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
constexpr char FIRMWARE_VERSION[] = "v0.5.0";

constexpr char WIFI_AP_SSID[] = "Microclimate-Setup";
constexpr char WIFI_AP_PASSWORD[] = "microclimate123";

constexpr uint32_t WIFI_CONNECTION_TIMEOUT = 30000;
constexpr uint32_t WIFI_RECONNECT_INTERVAL = 15000;

// ==================================================
// CUSTOM MAC ADDRESS
// ==================================================

constexpr uint8_t WIFI_CUSTOM_MAC[6] = {
    0x02, 0x4D, 0x43, 0x4C, 0x00, 0x01
};

// ==================================================
// NETWORK STORAGE
// ==================================================

constexpr char WIFI_NVS_NAMESPACE[] = "network";
constexpr char WIFI_NVS_SSID_KEY[] = "ssid";
constexpr char WIFI_NVS_PASSWORD_KEY[] = "password";

// ==================================================
// CLOUD CONFIGURATION
// ==================================================

constexpr char CLOUD_DEVICE_ID[] = "ESP32-01";

constexpr uint32_t CLOUD_SEND_INTERVAL = 60000;

constexpr uint32_t CLOUD_REQUEST_TIMEOUT = 10000;

// Events
constexpr uint16_t EVENT_QUEUE_SIZE = 64;
constexpr unsigned long EVENT_RETRY_INTERVAL = 10000;
constexpr int64_t MIN_VALID_TIMESTAMP = 1767225600LL;

// SCD41 CO2 sensor
constexpr uint8_t SCD41_ADDRESS = 0x62;
constexpr unsigned long CO2_MEASUREMENT_INTERVAL = 5000;
constexpr unsigned long CO2_POLL_INTERVAL = 1000;
constexpr unsigned long CO2_RETRY_INTERVAL = 10000;
constexpr unsigned long CO2_DATA_TIMEOUT = 15000;

// CO2 thresholds
constexpr uint16_t CO2_NORMAL_MAX = 1000;
constexpr uint16_t CO2_CRITICAL_MAX = 1500;
constexpr uint16_t CO2_HYSTERESIS = 50;