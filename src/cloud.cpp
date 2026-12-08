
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
#include "climate.h"

// ==================================================
// CLOUD MEASUREMENT
// ==================================================

struct CloudMeasurement {
    float temperature;
    float humidity;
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
    return time(nullptr) >= 1704067200;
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

    if (!document["success"].as<bool>()) {
        Serial.println("[CLOUD] Measurement rejected");
        return false;
    }

    Serial.println("[CLOUD] Measurement saved");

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
// MEASUREMENT TRANSMISSION
// ==================================================

static bool sendMeasurement(
    const CloudMeasurement& measurement
) {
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

    JsonDocument document;

    document["apiKey"] = CLOUD_API_KEY;
    document["deviceId"] = CLOUD_DEVICE_ID;
    document["temperature"] = measurement.temperature;
    document["humidity"] = measurement.humidity;
    document["status"] = measurement.status;

    String payload;
    serializeJson(document, payload);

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

    Serial.println("[CLOUD] Sending measurement");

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
// FREERTOS TASK
// ==================================================

static void cloudTask(void* parameter) {
    CloudMeasurement measurement;

    while (true) {
        if (
            xQueueReceive(
                cloudQueue,
                &measurement,
                portMAX_DELAY
            ) == pdTRUE
        ) {
            if (!sendMeasurement(measurement)) {
                Serial.println(
                    "[CLOUD] Transmission failed"
                );
            }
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

    CloudMeasurement measurement = {};

    measurement.temperature = temperature;
    measurement.humidity = humidity;

    snprintf(
        measurement.status,
        sizeof(measurement.status),
        "%s",
        getClimateStatus()
    );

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
