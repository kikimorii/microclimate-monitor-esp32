#include <Arduino.h>
#include <time.h>
#include <math.h>
#include <esp_timer.h>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

#include "events.h"
#include "sensor.h"
#include "scd41.h"
#include "climate.h"
#include "config.h"

// ==================================================
// EVENT STATE
// ==================================================

static QueueHandle_t eventQueue = nullptr;
static uint32_t droppedEventCount = 0;

static portMUX_TYPE eventMux = portMUX_INITIALIZER_UNLOCKED;

// ==================================================
// EVENT INITIALIZATION
// ==================================================

bool initializeEvents() {
    if (eventQueue != nullptr) {
        return true;
    }

    eventQueue = xQueueCreate(
        EVENT_QUEUE_SIZE,
        sizeof(DeviceEvent)
    );

    if (eventQueue == nullptr) {
        Serial.println("[EVENTS] Queue creation failed");
        return false;
    }

    Serial.printf(
        "[EVENTS] Initialized. Queue capacity: %u\n",
        EVENT_QUEUE_SIZE
    );

    return true;
}

// ==================================================
// EVENT INFORMATION
// ==================================================

const char* getEventTypeName(EventType type) {
    switch (type) {
        case EventType::DEVICE_STARTED:
            return "DEVICE_STARTED";

        case EventType::WIFI_CONNECTED:
            return "WIFI_CONNECTED";

        case EventType::WIFI_DISCONNECTED:
            return "WIFI_DISCONNECTED";

        case EventType::CRITICAL_ALARM:
            return "CRITICAL_ALARM";

        case EventType::ALARM_ACKNOWLEDGED:
            return "ALARM_ACKNOWLEDGED";

        case EventType::ALARM_CLEARED:
            return "ALARM_CLEARED";

        case EventType::SENSOR_ERROR:
            return "SENSOR_ERROR";

        case EventType::SENSOR_RECOVERED:
            return "SENSOR_RECOVERED";

        case EventType::SCD41_ERROR:
            return "SCD41_ERROR";

        case EventType::SCD41_RECOVERED:
            return "SCD41_RECOVERED";

        default:
            return "UNKNOWN_EVENT";
    }
}

const char* getEventSeverity(EventType type) {
    switch (type) {
        case EventType::WIFI_DISCONNECTED:
            return "WARNING";

        case EventType::CRITICAL_ALARM:
            return "CRITICAL";

        case EventType::SENSOR_ERROR:
        case EventType::SCD41_ERROR:
            return "ERROR";

        default:
            return "INFO";
    }
}

const char* getEventDescription(EventType type) {
    switch (type) {
        case EventType::DEVICE_STARTED:
            return "Device started";

        case EventType::WIFI_CONNECTED:
            return "Wi-Fi connection established";

        case EventType::WIFI_DISCONNECTED:
            return "Wi-Fi connection lost";

        case EventType::CRITICAL_ALARM:
            return "Critical climate deviation detected";

        case EventType::ALARM_ACKNOWLEDGED:
            return "Critical alarm acknowledged";

        case EventType::ALARM_CLEARED:
            return "Critical climate deviation cleared";

        case EventType::SENSOR_ERROR:
            return "SHT41 measurement error";

        case EventType::SENSOR_RECOVERED:
            return "SHT41 operation restored";

        case EventType::SCD41_ERROR:
            return "SCD41 measurement error";

        case EventType::SCD41_RECOVERED:
            return "SCD41 operation restored";

        default:
            return "Unknown event";
    }
}

// ==================================================
// EVENT REGISTRATION
// ==================================================

bool registerEvent(
    EventType type,
    bool includeMeasurement
) {
    if (eventQueue == nullptr) {
        return false;
    }

    DeviceEvent event{};

    event.type = type;
    event.uptimeUs = esp_timer_get_time();

    int64_t currentTime = static_cast<int64_t>(
        time(nullptr)
    );

    event.timestamp =
        currentTime >= MIN_VALID_TIMESTAMP
            ? currentTime
            : 0;

    // Validate SHT41 measurements
    event.hasMeasurement =
        includeMeasurement &&
        sensorOK &&
        isfinite(temperature) &&
        isfinite(humidity) &&
        temperature >= -40.0 &&
        temperature <= 125.0 &&
        humidity >= 0.0 &&
        humidity <= 100.0;

    if (event.hasMeasurement) {
        event.temperature = temperature;
        event.humidity = humidity;
    }

    // Validate SCD41 measurement independently
    event.hasCO2 =
        includeMeasurement &&
        co2SensorOK &&
        co2 > 0;

    if (event.hasCO2) {
        event.co2 = co2;
    }

    // Capture climate status independently
    event.hasStatus = includeMeasurement;

    if (event.hasStatus) {
        snprintf(
            event.status,
            sizeof(event.status),
            "%s",
            getClimateStatus()
        );
    }

    // Add event to the queue
    if (xQueueSend(eventQueue, &event, 0) != pdTRUE) {
        portENTER_CRITICAL(&eventMux);
        droppedEventCount++;
        portEXIT_CRITICAL(&eventMux);

        Serial.printf(
            "[EVENTS] Queue full. Dropped: %s\n",
            getEventTypeName(type)
        );

        return false;
    }

    Serial.printf(
        "[EVENTS] Registered: %s [%s]. Pending: %u\n",
        getEventTypeName(type),
        getEventSeverity(type),
        getPendingEventCount()
    );

    return true;
}

// ==================================================
// EVENT QUEUE
// ==================================================

bool peekEvent(DeviceEvent& event) {
    if (eventQueue == nullptr) {
        return false;
    }

    return xQueuePeek(
        eventQueue,
        &event,
        0
    ) == pdTRUE;
}

bool removeEvent() {
    if (eventQueue == nullptr) {
        return false;
    }

    DeviceEvent event{};

    return xQueueReceive(
        eventQueue,
        &event,
        0
    ) == pdTRUE;
}

uint16_t getPendingEventCount() {
    if (eventQueue == nullptr) {
        return 0;
    }

    return static_cast<uint16_t>(
        uxQueueMessagesWaiting(eventQueue)
    );
}

uint32_t getDroppedEventCount() {
    portENTER_CRITICAL(&eventMux);
    uint32_t count = droppedEventCount;
    portEXIT_CRITICAL(&eventMux);

    return count;
}