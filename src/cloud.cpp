
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <time.h>
#include <math.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"

#include "cloud.h"
#include "config.h"
#include "secrets.h"
#include "cloud_certificates.h"
#include "network_manager.h"
#include "sensor.h"
#include "scd41.h"
#include "climate.h"
#include "events.h"
#include <esp_timer.h>

// ==================================================
// CLOUD MEASUREMENT
// ==================================================

struct CloudMeasurement {
    float temperature;
    float humidity;

    bool hasCO2;
    uint16_t co2;

    char status[33];
};

// ==================================================
// CLOUD STATE
// ==================================================

static QueueHandle_t cloudQueue = nullptr;
static TaskHandle_t cloudTaskHandle = nullptr;

static bool cloudInitialized = false;
static bool timeSyncStarted = false;

static uint32_t lastCloudSend = 0;

// ==================================================
// TIME SYNCHRONIZATION
// ==================================================

static bool isTimeSynchronized() {
    return time(nullptr) >= MIN_VALID_TIMESTAMP;
}

// ==================================================
// SERVER RESPONSE
// ==================================================

static bool processResponse(const String& response) {
    JsonDocument document;

    DeserializationError error =
        deserializeJson(document, response);

    if (error) {
        Serial.println("[CLOUD] Invalid server response");
        return false;
    }

    if (!document["success"].is<bool>()) {
        Serial.println("[CLOUD] Missing success field");
        return false;
    }

    const char* message =
        document["message"] | "Unknown server response";

    if (!document["success"].as<bool>()) {
        Serial.printf(
            "[CLOUD] Request rejected: %s\n",
            message
        );

        return false;
    }

    Serial.printf(
        "[CLOUD] %s\n",
        message
    );

    return true;
}

// ==================================================
// REDIRECT HANDLING
// ==================================================

static bool followRedirect(const String& url) {
    if (!url.startsWith(
        "https://script.googleusercontent.com/"
    )) {
        Serial.println("[CLOUD] Invalid redirect URL");
        return false;
    }

    WiFiClientSecure client;
    client.setCACert(CLOUD_ROOT_CA);
    client.setHandshakeTimeout(10);

    HTTPClient http;

    http.setConnectTimeout(CLOUD_REQUEST_TIMEOUT);
    http.setTimeout(CLOUD_REQUEST_TIMEOUT);

    if (!http.begin(client, url)) {
        Serial.println("[CLOUD] Redirect initialization failed");
        return false;
    }

    int httpCode = http.GET();

    bool success = false;

    if (httpCode == HTTP_CODE_OK) {
        success = processResponse(http.getString());
    } else {
        Serial.printf(
            "[CLOUD] Redirect HTTP error: %d\n",
            httpCode
        );
    }

    http.end();

    return success;
}

// ==================================================
// JSON TRANSMISSION
// ==================================================

static bool sendJson(const String& payload) {
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("[CLOUD] Wi-Fi unavailable");
        return false;
    }

    if (!isTimeSynchronized()) {
        Serial.println("[CLOUD] Time not synchronized");
        return false;
    }

    if (!String(CLOUD_API_URL).startsWith(
        "https://script.google.com/"
    )) {
        Serial.println("[CLOUD] Invalid API URL");
        return false;
    }

    WiFiClientSecure client;
    client.setCACert(CLOUD_ROOT_CA);
    client.setHandshakeTimeout(10);

    HTTPClient http;

    http.setConnectTimeout(CLOUD_REQUEST_TIMEOUT);
    http.setTimeout(CLOUD_REQUEST_TIMEOUT);

    http.setFollowRedirects(
        HTTPC_DISABLE_FOLLOW_REDIRECTS
    );

    if (!http.begin(client, CLOUD_API_URL)) {
        Serial.println("[CLOUD] HTTP initialization failed");
        return false;
    }

    const char* headers[] = {
        "Location"
    };

    http.collectHeaders(headers, 1);

    http.addHeader(
        "Content-Type",
        "application/json"
    );

    int httpCode = http.POST(payload);

    bool success = false;

    if (httpCode == HTTP_CODE_OK) {
        success = processResponse(http.getString());

        http.end();

    } else if (
        httpCode == HTTP_CODE_FOUND ||
        httpCode == HTTP_CODE_SEE_OTHER
    ) {
        String redirectUrl = http.header("Location");

        http.end();

        success = followRedirect(redirectUrl);

    } else {
        Serial.printf(
            "[CLOUD] HTTP error: %d\n",
            httpCode
        );

        http.end();
    }

    return success;
}

// ==================================================
// MEASUREMENT TRANSMISSION
// ==================================================

static bool sendMeasurement(
    const CloudMeasurement& measurement
) {
    JsonDocument document;

    document["apiKey"] = CLOUD_API_KEY;
    document["type"] = "measurement";
    document["deviceId"] = CLOUD_DEVICE_ID;
    document["temperature"] = measurement.temperature;
    document["humidity"] = measurement.humidity;
    document["status"] = measurement.status;

    if (measurement.hasCO2) {
        document["co2"] = measurement.co2;
    }

    String payload;
    serializeJson(document, payload);

    Serial.println("[CLOUD] Sending measurement");

    return sendJson(payload);
}

// ==================================================
// EVENT TIMESTAMP
// ==================================================

static int64_t resolveEventTimestamp(
    const DeviceEvent& event
) {
    if (event.timestamp >= MIN_VALID_TIMESTAMP) {
        return event.timestamp;
    }

    if (!isTimeSynchronized()) {
        return 0;
    }

    int64_t currentTimestamp =
        static_cast<int64_t>(time(nullptr));

    int64_t currentUptimeUs = esp_timer_get_time();

    if (currentUptimeUs < event.uptimeUs) {
        return 0;
    }

    int64_t elapsedSeconds =
        (currentUptimeUs - event.uptimeUs) / 1000000LL;

    int64_t eventTimestamp =
        currentTimestamp - elapsedSeconds;

    if (eventTimestamp < MIN_VALID_TIMESTAMP) {
        return 0;
    }

    return eventTimestamp;
}

// ==================================================
// EVENT TRANSMISSION
// ==================================================

static bool sendEvent(const DeviceEvent& event) {
    JsonDocument document;

    document["apiKey"] = CLOUD_API_KEY;
    document["type"] = "event";
    document["deviceId"] = CLOUD_DEVICE_ID;

    document["eventType"] =
        getEventTypeName(event.type);

    document["severity"] =
        getEventSeverity(event.type);

    document["description"] =
        getEventDescription(event.type);

    // Resolve event timestamp
    int64_t timestamp = resolveEventTimestamp(event);

    if (timestamp >= MIN_VALID_TIMESTAMP) {
        time_t eventTime = static_cast<time_t>(timestamp);

        struct tm timeInfo {};

        if (gmtime_r(&eventTime, &timeInfo) != nullptr) {
            char timestampBuffer[25];

            if (strftime(
                timestampBuffer,
                sizeof(timestampBuffer),
                "%Y-%m-%dT%H:%M:%SZ",
                &timeInfo
            ) > 0) {
                document["timestamp"] = timestampBuffer;
            }
        }
    }

    // Include SHT41 measurements if available
    if (event.hasMeasurement) {
        document["temperature"] = event.temperature;
        document["humidity"] = event.humidity;
    }

    // Include SCD41 measurement if available
    if (event.hasCO2 &&
        event.co2 >= 1 &&
        event.co2 <= 40000) {
        document["co2"] = event.co2;
    }

    // Include climate status independently
    if (event.hasStatus) {
        document["status"] = event.status;
    }

    String payload;
    serializeJson(document, payload);

    Serial.printf(
        "[CLOUD] Sending event: %s\n",
        getEventTypeName(event.type)
    );

    return sendJson(payload);
}

// ==================================================
// FREERTOS TASK
// ==================================================

static void cloudTask(void* parameter) {
    CloudMeasurement measurement;
    DeviceEvent event;

    uint32_t lastEventAttempt = 0;
    bool eventRetryPending = false;

    while (true) {
        // Process pending measurements
        if (
            xQueueReceive(
                cloudQueue,
                &measurement,
                pdMS_TO_TICKS(100)
            ) == pdTRUE
        ) {
            if (!sendMeasurement(measurement)) {
                Serial.println(
                    "[CLOUD] Transmission failed"
                );
            }
        }

        // Check network availability
        if (WiFi.status() != WL_CONNECTED) {
            continue;
        }

        // Wait for time synchronization
        if (!isTimeSynchronized()) {
            continue;
        }

        // Check pending events
        if (!peekEvent(event)) {
            eventRetryPending = false;
            continue;
        }

        uint32_t now = millis();

        // Wait before retrying failed transmission
        if (
            eventRetryPending &&
            now - lastEventAttempt < EVENT_RETRY_INTERVAL
        ) {
            continue;
        }

        // Send the oldest pending event
        if (sendEvent(event)) {
            removeEvent();

            eventRetryPending = false;

            Serial.printf(
                "[EVENTS] Delivered: %s. Pending: %u\n",
                getEventTypeName(event.type),
                getPendingEventCount()
            );

        } else {
            lastEventAttempt = millis();
            eventRetryPending = true;

            Serial.printf(
                "[EVENTS] Delivery failed: %s. Retry in %lu ms\n",
                getEventTypeName(event.type),
                EVENT_RETRY_INTERVAL
            );
        }
    }
}

// ==================================================
// CLOUD INITIALIZATION
// ==================================================

void initializeCloud() {
    if (cloudInitialized) {
        return;
    }

    cloudQueue = xQueueCreate(
        1,
        sizeof(CloudMeasurement)
    );

    if (cloudQueue == nullptr) {
        Serial.println("[CLOUD] Queue creation failed");
        return;
    }

    BaseType_t result = xTaskCreatePinnedToCore(
        cloudTask,
        "CloudTask",
        12288,
        nullptr,
        1,
        &cloudTaskHandle,
        0
    );

    if (result != pdPASS) {
        vQueueDelete(cloudQueue);

        cloudQueue = nullptr;
        cloudTaskHandle = nullptr;

        Serial.println("[CLOUD] Task creation failed");
        return;
    }

    lastCloudSend = millis();

    cloudInitialized = true;

    Serial.println("[CLOUD] Cloud module initialized");
}

// ==================================================
// CLOUD UPDATE
// ==================================================

void updateCloud() {
    if (!cloudInitialized) {
        return;
    }

    if (!isNetworkConnected()) {
        return;
    }

    if (!timeSyncStarted) {
        configTime(
            0,
            0,
            "time.google.com",
            "pool.ntp.org"
        );

        timeSyncStarted = true;

        Serial.println("[CLOUD] Time synchronization started");
    }

    if (!isTimeSynchronized()) {
        return;
    }

    uint32_t now = millis();

    if (now - lastCloudSend < CLOUD_SEND_INTERVAL) {
        return;
    }

    // Validate SHT41 measurements
    if (
        !sensorOK ||
        !isfinite(temperature) ||
        !isfinite(humidity) ||
        temperature < -40.0f ||
        temperature > 125.0f ||
        humidity < 0.0f ||
        humidity > 100.0f
    ) {
        return;
    }

    // Prepare measurement snapshot
    CloudMeasurement measurement = {};

    measurement.temperature = temperature;
    measurement.humidity = humidity;

    // Validate SCD41 measurement independently
    measurement.hasCO2 =
        co2SensorOK &&
        co2 >= 1 &&
        co2 <= 40000;

    if (measurement.hasCO2) {
        measurement.co2 = co2;
    }

    // Capture current climate status
    snprintf(
        measurement.status,
        sizeof(measurement.status),
        "%s",
        getClimateStatus()
    );

    // Add measurement to the cloud queue
    if (
        xQueueSend(
            cloudQueue,
            &measurement,
            0
        ) == pdTRUE
    ) {
        lastCloudSend = now;
    }
}