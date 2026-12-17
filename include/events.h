#pragma once

#include <Arduino.h>

// ==================================================
// EVENT TYPES
// ==================================================

enum class EventType : uint8_t {
    DEVICE_STARTED,
    WIFI_CONNECTED,
    WIFI_DISCONNECTED,
    CRITICAL_ALARM,
    ALARM_ACKNOWLEDGED,
    ALARM_CLEARED,
    SENSOR_ERROR,
    SENSOR_RECOVERED,
    SCD41_ERROR,
    SCD41_RECOVERED
};

// ==================================================
// EVENT DATA
// ==================================================

struct DeviceEvent {
    EventType type;

    int64_t timestamp;
    int64_t uptimeUs;

    bool hasMeasurement;
    bool hasCO2;
    bool hasStatus;

    float temperature;
    float humidity;
    uint16_t co2;

    char status[33];
};

// ==================================================
// EVENT MODULE
// ==================================================

bool initializeEvents();

bool registerEvent(
    EventType type,
    bool includeMeasurement = false
);

// ==================================================
// EVENT QUEUE
// ==================================================

bool peekEvent(DeviceEvent& event);

bool removeEvent();

uint16_t getPendingEventCount();

uint32_t getDroppedEventCount();

// ==================================================
// EVENT INFORMATION
// ==================================================

const char* getEventTypeName(EventType type);

const char* getEventSeverity(EventType type);

const char* getEventDescription(EventType type);