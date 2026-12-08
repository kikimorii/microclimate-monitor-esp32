#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>

#include "network_manager.h"
#include "web_portal.h"
#include "web_page.h"

// ==================================================
// WEB SERVER STATE
// ==================================================

static WebServer server(80);

static bool portalInitialized = false;
static bool portalActive = false;
static bool scanInProgress = false;

// ==================================================
// ACCESS CONTROL
// ==================================================

static bool checkPortalAccess() {
    if (!isAccessPointActive()) {
        server.send(403, "text/plain", "Access denied");
        return false;
    }

    if (server.client().localIP() != WiFi.softAPIP()) {
        server.send(403, "text/plain", "Access denied");
        return false;
    }

    return true;
}

// ==================================================
// JSON UTILITIES
// ==================================================

static String escapeJson(const String& value) {
    String result;

    for (size_t i = 0; i < value.length(); i++) {
        unsigned char c = value[i];

        switch (c) {
            case '"':
                result += "\\\"";
                break;

            case '\\':
                result += "\\\\";
                break;

            case '\n':
                result += "\\n";
                break;

            case '\r':
                result += "\\r";
                break;

            case '\t':
                result += "\\t";
                break;

            default:
                if (c < 32) {
                    char buffer[7];

                    snprintf(
                        buffer,
                        sizeof(buffer),
                        "\\u%04x",
                        static_cast<unsigned int>(c)
                    );

                    result += buffer;
                } else {
                    result += static_cast<char>(c);
                }

                break;
        }
    }

    return result;
}

static void sendJson(
    int statusCode,
    const String& json
) {
    server.sendHeader("Cache-Control", "no-store");

    server.send(
        statusCode,
        "application/json; charset=utf-8",
        json
    );
}

static void sendError(
    int statusCode,
    const String& message
) {
    String json = "{\"success\":false,\"message\":\"";

    json += escapeJson(message);
    json += "\"}";

    sendJson(statusCode, json);
}

// ==================================================
// ROOT PAGE
// ==================================================

static void handleRoot() {
    if (!checkPortalAccess()) {
        return;
    }

    server.sendHeader("Cache-Control", "no-store");

    server.send_P(
        200,
        "text/html; charset=utf-8",
        PAGE
    );
}

// ==================================================
// NETWORK SCANNING
// ==================================================

static void handleScan() {
    if (!checkPortalAccess()) {
        return;
    }

    if (getNetworkState() == NetworkState::Connecting) {
        sendError(409, "Connection in progress");
        return;
    }

    if (scanInProgress) {
        sendJson(
            202,
            "{\"success\":true,\"scanning\":true}"
        );

        return;
    }

    WiFi.scanDelete();

    int16_t result = WiFi.scanNetworks(true);

    if (result == WIFI_SCAN_FAILED) {
        sendError(500, "Failed to start network scan");
        return;
    }

    scanInProgress = true;

    Serial.println("[WEB] Network scan started");

    sendJson(
        202,
        "{\"success\":true,\"scanning\":true}"
    );
}

static void handleScanResults() {
    if (!checkPortalAccess()) {
        return;
    }

    if (!scanInProgress) {
        sendError(409, "No active scan");
        return;
    }

    int16_t count = WiFi.scanComplete();

    if (count == WIFI_SCAN_RUNNING) {
        sendJson(
            202,
            "{\"success\":true,\"scanning\":true}"
        );

        return;
    }

    if (count < 0) {
        scanInProgress = false;

        WiFi.scanDelete();

        sendError(500, "Network scan failed");
        return;
    }

    String json =
        "{\"success\":true,"
        "\"scanning\":false,"
        "\"networks\":[";

    bool first = true;

    for (int16_t i = 0; i < count; i++) {
        String ssid = WiFi.SSID(i);

        if (ssid.isEmpty()) {
            continue;
        }

        if (!first) {
            json += ",";
        }

        first = false;

        json += "{\"ssid\":\"";
        json += escapeJson(ssid);

        json += "\",\"rssi\":";
        json += String(WiFi.RSSI(i));

        json += ",\"channel\":";
        json += String(WiFi.channel(i));

        json += ",\"secure\":";

        json += (
            WiFi.encryptionType(i) == WIFI_AUTH_OPEN
            ? "false"
            : "true"
        );

        json += "}";
    }

    json += "]}";

    scanInProgress = false;

    WiFi.scanDelete();

    Serial.printf(
        "[WEB] Networks found: %d\n",
        count
    );

    sendJson(200, json);
}

// ==================================================
// NETWORK CONNECTION
// ==================================================

static void handleConnect() {
    if (!checkPortalAccess()) {
        return;
    }

    if (scanInProgress) {
        sendError(409, "Network scan in progress");
        return;
    }

    if (getNetworkState() == NetworkState::Connecting) {
        sendError(409, "Connection already in progress");
        return;
    }

    if (!server.hasArg("ssid")) {
        sendError(400, "Network name is required");
        return;
    }

    String ssid = server.arg("ssid");
    String password = server.arg("password");

    if (ssid.isEmpty() ||
        ssid.length() > 32 ||
        password.length() > 64) {

        sendError(400, "Invalid network credentials");
        return;
    }

    if (!connectNetwork(ssid, password)) {
        sendError(500, "Failed to start connection");
        return;
    }

    Serial.print("[WEB] Connection requested: ");
    Serial.println(ssid);

    sendJson(
        202,
        "{\"success\":true,"
        "\"message\":\"Connection started\"}"
    );
}

// ==================================================
// NETWORK STATUS
// ==================================================

static void handleStatus() {
    if (!checkPortalAccess()) {
        return;
    }

    String json = "{\"success\":true";

    json += ",\"status\":\"";
    json += escapeJson(getNetworkStatus());
    json += "\"";

    json += ",\"connected\":";
    json += isNetworkConnected() ? "true" : "false";

    json += ",\"ssid\":\"";
    json += escapeJson(getNetworkSSID());
    json += "\"";

    json += ",\"ip\":\"";
    json += escapeJson(getNetworkIP());
    json += "\"";

    json += ",\"apIp\":\"";
    json += escapeJson(getAccessPointIP());
    json += "\"";

    json += ",\"rssi\":";
    json += String(getNetworkRSSI());

    json += ",\"accessPoint\":";
    json += isAccessPointActive() ? "true" : "false";

    json += ",\"savedNetwork\":";
    json += hasSavedNetwork() ? "true" : "false";

    json += "}";

    sendJson(200, json);
}

// ==================================================
// NOT FOUND
// ==================================================

static void handleNotFound() {
    if (!checkPortalAccess()) {
        return;
    }

    sendError(404, "Not found");
}

// ==================================================
// PORTAL INITIALIZATION
// ==================================================

void initializeWebPortal() {
    if (portalInitialized) {
        return;
    }

    server.on("/", HTTP_GET, handleRoot);

    server.on(
        "/api/scan",
        HTTP_POST,
        handleScan
    );

    server.on(
        "/api/scan/results",
        HTTP_GET,
        handleScanResults
    );

    server.on(
        "/api/connect",
        HTTP_POST,
        handleConnect
    );

    server.on(
        "/api/status",
        HTTP_GET,
        handleStatus
    );

    server.onNotFound(handleNotFound);

    portalInitialized = true;

    Serial.println("[WEB] Portal initialized");
}

// ==================================================
// PORTAL MANAGEMENT
// ==================================================

bool startWebPortal() {
    if (!portalInitialized ||
        !isAccessPointActive()) {

        return false;
    }

    if (portalActive) {
        return true;
    }

    server.begin();

    portalActive = true;

    Serial.println("[WEB] Portal started");

    Serial.print("[WEB] URL: http://");
    Serial.println(getAccessPointIP());

    return true;
}

void stopWebPortal() {
    if (!portalActive) {
        return;
    }

    server.stop();

    portalActive = false;

    Serial.println("[WEB] Portal stopped");
}

bool isWebPortalActive() {
    return portalActive;
}

// ==================================================
// PORTAL UPDATE
// ==================================================

void updateWebPortal() {
    if (!portalInitialized) {
        return;
    }

    if (scanInProgress && !portalActive) {
        if (WiFi.scanComplete() != WIFI_SCAN_RUNNING) {
            WiFi.scanDelete();
            scanInProgress = false;
        }
    }

    if (isAccessPointActive()) {
        if (!portalActive) {
            startWebPortal();
        }
    } else {
        if (portalActive) {
            stopWebPortal();
        }
    }

    if (portalActive) {
        server.handleClient();
    }
}
