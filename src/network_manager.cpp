#include <Arduino.h>
#include <WiFi.h>
#include <Preferences.h>
#include <esp_mac.h>

#include "config.h"
#include "network_manager.h"
#include "events.h"

// ==================================================
// NETWORK STATE
// ==================================================

static NetworkState networkState = NetworkState::Disabled;

static bool networkInitialized = false;
static bool accessPointActive = false;
static bool reconnectEnabled = false;
static bool saveOnConnect = false;
static bool apShutdownPending = false;
static uint32_t apShutdownStart = 0;
constexpr uint32_t AP_SHUTDOWN_DELAY = 30000;
constexpr uint32_t AP_FALLBACK_DELAY = 60000;
static bool outageActive = false;
static uint32_t outageStart = 0;
static uint32_t lastAPAttempt = 0;
static bool apAttempted = false;

static uint32_t connectionStart = 0;
static uint32_t lastReconnectAttempt = 0;

static String savedSSID;
static String savedPassword;

static String pendingSSID;
static String pendingPassword;

// ==================================================
// NETWORK STORAGE
// ==================================================

static void loadNetworkSettings() {
    Preferences preferences;

    if (!preferences.begin(WIFI_NVS_NAMESPACE, true)) {
        Serial.println("[NET] No saved network settings");
        return;
    }

    savedSSID = preferences.getString(
        WIFI_NVS_SSID_KEY, ""
    );

    savedPassword = preferences.getString(
        WIFI_NVS_PASSWORD_KEY, ""
    );

    preferences.end();

    if (!savedSSID.isEmpty()) {
        Serial.print("[NET] Saved network: ");
        Serial.println(savedSSID);
    }
}

static bool saveNetworkSettings(
    const String& ssid,
    const String& password
) {
    Preferences preferences;

    if (!preferences.begin(WIFI_NVS_NAMESPACE, false)) {
        Serial.println("[NET] Failed to open NVS");
        return false;
    }

    size_t ssidWritten = preferences.putString(
        WIFI_NVS_SSID_KEY,
        ssid
    );

    size_t passwordWritten = preferences.putString(
        WIFI_NVS_PASSWORD_KEY,
        password
    );

    bool success =
        ssidWritten == ssid.length() &&
        passwordWritten == password.length() &&
        preferences.isKey(WIFI_NVS_SSID_KEY) &&
        preferences.isKey(WIFI_NVS_PASSWORD_KEY) &&
        preferences.getString(WIFI_NVS_SSID_KEY, "") == ssid &&
        preferences.getString(WIFI_NVS_PASSWORD_KEY, "") == password;

    preferences.end();

    if (!success) {
        Serial.println("[NET] Failed to save settings");
        return false;
    }

    savedSSID = ssid;
    savedPassword = password;

    Serial.println("[NET] Network settings saved");

    return true;
}

// ==================================================
// ACCESS POINT MANAGEMENT
// ==================================================

bool startAccessPoint() {
    if (!networkInitialized) {
        return false;
    }

    if (accessPointActive) {
        return true;
    }

    if (!WiFi.mode(WIFI_AP_STA)) {
        Serial.println("[NET] Failed to enable AP mode");
        return false;
    }

    if (!WiFi.softAP(
        WIFI_AP_SSID,
        WIFI_AP_PASSWORD
    )) {
        Serial.println("[NET] Failed to start access point");
        return false;
    }

    accessPointActive = true;

    if (networkState != NetworkState::Connecting &&
        networkState != NetworkState::Connected &&
        networkState != NetworkState::Error) {

        networkState = NetworkState::AccessPoint;
    }

    Serial.println("[NET] Access point started");

    Serial.print("[NET] AP SSID: ");
    Serial.println(WIFI_AP_SSID);

    Serial.print("[NET] AP MAC: ");
    Serial.println(WiFi.softAPmacAddress());

    Serial.print("[NET] AP IP: ");
    Serial.println(WiFi.softAPIP());

    return true;
}

void stopAccessPoint() {
    if (!accessPointActive) {
        return;
    }

    if (!WiFi.softAPdisconnect(true)) {
        Serial.println("[NET] Failed to stop access point");
        return;
    }

    accessPointActive = false;
    apShutdownPending = false;

    if (networkState == NetworkState::AccessPoint) {
        networkState = NetworkState::Disconnected;
    }

    Serial.println("[NET] Access point stopped");
}

bool isAccessPointActive() {
    return accessPointActive;
}

// ==================================================
// CONNECTION MANAGEMENT
// ==================================================

static bool beginConnection(
    const String& ssid,
    const String& password,
    bool saveSettings
) {
    if (!networkInitialized ||
        ssid.isEmpty() ||
        ssid.length() > 32 ||
        password.length() > 64 ||
        networkState == NetworkState::Connecting) {

        return false;
    }

    apShutdownPending = false;
    if (networkState == NetworkState::Connected) {
        registerEvent(EventType::WIFI_DISCONNECTED, true);
    }
    WiFi.disconnect(false, false);

    pendingSSID = ssid;
    pendingPassword = password;

    saveOnConnect = saveSettings;

    connectionStart = millis();
    lastReconnectAttempt = connectionStart;

    networkState = NetworkState::Connecting;

    Serial.print("[NET] Connecting to: ");
    Serial.println(pendingSSID);

    WiFi.begin(
        pendingSSID.c_str(),
        pendingPassword.c_str()
    );

    return true;
}

bool connectNetwork(
    const String& ssid,
    const String& password
) {
    if (!beginConnection(ssid, password, true)) {
        return false;
    }

    reconnectEnabled = true;

    return true;
}

void disconnectNetwork() {
    if (!networkInitialized) {
        return;
    }

    reconnectEnabled = false;
    outageActive = false;
    saveOnConnect = false;

    apShutdownPending = false;
    if (networkState == NetworkState::Connected) {
        registerEvent(EventType::WIFI_DISCONNECTED, true);
    }
    WiFi.disconnect(false, false);

    pendingSSID = "";
    pendingPassword = "";

    networkState = accessPointActive
        ? NetworkState::AccessPoint
        : NetworkState::Disconnected;

    Serial.println("[NET] Network disconnected");
}

void clearNetworkSettings() {
    disconnectNetwork();

    Preferences preferences;

    if (!preferences.begin(WIFI_NVS_NAMESPACE, false)) {
        networkState = NetworkState::Error;
        Serial.println("[NET] Failed to open NVS");
        return;
    }

    bool success = preferences.clear();

    preferences.end();

    if (!success) {
        networkState = NetworkState::Error;
        Serial.println("[NET] Failed to clear settings");
        return;
    }

    savedSSID = "";
    savedPassword = "";

    Serial.println("[NET] Network settings cleared");

    startAccessPoint();
}

// ==================================================
// NETWORK INITIALIZATION
// ==================================================

void initializeNetwork() {
    Serial.println();
    Serial.println("[NET] Initializing network");

    // Read factory MAC address
    uint8_t factoryMac[6] = {0};

    esp_err_t result =
        esp_efuse_mac_get_default(factoryMac);

    bool validFactoryMac = false;

    if (result == ESP_OK &&
        (factoryMac[0] & 0x01) == 0) {

        for (uint8_t i = 0; i < 6; i++) {
            if (factoryMac[i] != 0) {
                validFactoryMac = true;
                break;
            }
        }
    }

    // Use custom MAC only if factory MAC is invalid
    if (!validFactoryMac) {
        Serial.println("[NET] Invalid factory MAC");

        uint8_t customMac[6];

        memcpy(
            customMac,
            WIFI_CUSTOM_MAC,
            sizeof(customMac)
        );

        result = esp_base_mac_addr_set(customMac);

        if (result != ESP_OK) {
            Serial.println("[NET] Failed to set custom MAC");

            networkState = NetworkState::Error;
            return;
        }

        Serial.println("[NET] Custom MAC assigned");
    }

    // Disable automatic SDK credential storage
    WiFi.persistent(false);

    if (!WiFi.mode(WIFI_STA)) {
        Serial.println("[NET] Wi-Fi initialization failed");

        networkState = NetworkState::Error;
        return;
    }

    // Reconnection is managed by this module
    WiFi.setAutoReconnect(false);

    networkInitialized = true;
    networkState = NetworkState::Disconnected;

    Serial.print("[NET] STA MAC: ");
    Serial.println(WiFi.macAddress());

    loadNetworkSettings();

    if (hasSavedNetwork()) {
        reconnectEnabled = true;
        outageActive = true;
        outageStart = millis();
        apAttempted = false;

        beginConnection(
            savedSSID,
            savedPassword,
            false
        );
    } else {
        if (!startAccessPoint()) {
            networkState = NetworkState::Error;
        }
    }
}

// ==================================================
// CONNECTION RESULT HANDLERS
// ==================================================

static void handleConnectionSuccess() {
    networkState = NetworkState::Connected;
    outageActive = false;

    bool settingsSaved = true;

    if (saveOnConnect) {
        settingsSaved = saveNetworkSettings(
            pendingSSID,
            pendingPassword
        );
    }

    saveOnConnect = false;
    pendingSSID = "";
    pendingPassword = "";

    Serial.println("[NET] Wi-Fi connected");
    registerEvent(EventType::WIFI_CONNECTED, true);

    String staMac = WiFi.macAddress();
    Serial.print("[NET] Connected STA MAC: ");
    Serial.println(staMac);
    if (staMac == "00:00:00:00:00:00" || staMac.isEmpty()) {
        Serial.println("[NET] WARNING: Invalid STA MAC");
    }

    Serial.print("[NET] SSID: ");
    Serial.println(WiFi.SSID());

    Serial.print("[NET] IP: ");
    Serial.println(WiFi.localIP());

    Serial.print("[NET] RSSI: ");
    Serial.print(WiFi.RSSI());
    Serial.println(" dBm");

    if (accessPointActive && settingsSaved) {
        apShutdownStart = millis();
        apShutdownPending = true;
        Serial.println("[NET] AP shutdown scheduled in 30 seconds");
    } else if (!settingsSaved) {
        apShutdownPending = false;
        if (!accessPointActive) {
            startAccessPoint();
        }
        Serial.println("[NET] AP kept active: settings not saved");
    }
}

static void handleConnectionTimeout() {
    apShutdownPending = false;
    WiFi.disconnect(false, false);

    bool manualConnection = saveOnConnect;

    saveOnConnect = false;
    pendingSSID = "";
    pendingPassword = "";

    networkState = NetworkState::Error;
    lastReconnectAttempt = millis();

    // Wait for user input after a failed manual attempt
    if (manualConnection) {
        reconnectEnabled = false;
        outageActive = false;
    }

    Serial.println("[NET] Connection timeout");

    if (manualConnection || !reconnectEnabled) {
        startAccessPoint();
    }
}

// ==================================================
// NETWORK UPDATE
// ==================================================

void updateNetwork() {
    if (!networkInitialized) {
        return;
    }

    uint32_t now = millis();

    // Start fallback AP after a continuous outage.
    if (outageActive && reconnectEnabled && !accessPointActive &&
        WiFi.status() != WL_CONNECTED &&
        now - outageStart >= AP_FALLBACK_DELAY &&
        (!apAttempted || now - lastAPAttempt >= WIFI_RECONNECT_INTERVAL)) {
        apAttempted = true;
        lastAPAttempt = now;
        Serial.println("[NET] Wi-Fi unavailable for 60 seconds; starting AP");
        startAccessPoint();
    }

    // Handle active connection attempt
    if (networkState == NetworkState::Connecting) {
        if (WiFi.status() == WL_CONNECTED) {
            handleConnectionSuccess();
            return;
        }

        if (now - connectionStart >=
            WIFI_CONNECTION_TIMEOUT) {

            handleConnectionTimeout();
        }

        return;
    }

    // Detect connection loss
    if (networkState == NetworkState::Connected) {
        if (WiFi.status() != WL_CONNECTED) {
            apShutdownPending = false;
            networkState = NetworkState::Disconnected;
            lastReconnectAttempt = now;
            outageActive = reconnectEnabled;
            outageStart = now;
            apAttempted = false;

            Serial.println("[NET] Connection lost");
            registerEvent(EventType::WIFI_DISCONNECTED, true);
        } else if (apShutdownPending && accessPointActive &&
                   now - apShutdownStart >= AP_SHUTDOWN_DELAY) {
            stopAccessPoint();
            // Retry after another delay if shutdown failed.
            if (accessPointActive) {
                apShutdownStart = now;
            }
        }

        return;
    }

    // Automatic reconnection
    if (reconnectEnabled &&
        hasSavedNetwork() &&
        now - lastReconnectAttempt >=
            WIFI_RECONNECT_INTERVAL) {

        Serial.println("[NET] Reconnecting...");

        beginConnection(
            savedSSID,
            savedPassword,
            false
        );
    }
}

// ==================================================
// NETWORK INFORMATION
// ==================================================

NetworkState getNetworkState() {
    return networkState;
}

bool isNetworkConnected() {
    return networkInitialized &&
           WiFi.status() == WL_CONNECTED;
}

bool hasSavedNetwork() {
    return !savedSSID.isEmpty();
}

String getNetworkSSID() {
    if (isNetworkConnected()) {
        return WiFi.SSID();
    }

    if (networkState == NetworkState::Connecting) {
        return pendingSSID;
    }

    return savedSSID;
}

String getNetworkIP() {
    if (!isNetworkConnected()) {
        return "-";
    }

    return WiFi.localIP().toString();
}

String getAccessPointIP() {
    if (!accessPointActive) {
        return "-";
    }

    return WiFi.softAPIP().toString();
}

int32_t getNetworkRSSI() {
    if (!isNetworkConnected()) {
        return 0;
    }

    return WiFi.RSSI();
}

const char* getNetworkStatus() {
    switch (networkState) {
        case NetworkState::Disabled:
            return "DISABLED";

        case NetworkState::Disconnected:
            return "DISCONNECTED";

        case NetworkState::Connecting:
            return "CONNECTING";

        case NetworkState::Connected:
            return "CONNECTED";

        case NetworkState::AccessPoint:
            return "SETUP MODE";

        case NetworkState::Error:
            return "ERROR";

        default:
            return "UNKNOWN";
    }
}
