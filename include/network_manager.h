#pragma once

#include <Arduino.h>

// ==================================================
// NETWORK STATES
// ==================================================

enum class NetworkState : uint8_t {
    Disabled,
    Disconnected,
    Connecting,
    Connected,
    AccessPoint,
    Error
};

// ==================================================
// INITIALIZATION AND UPDATE
// ==================================================

void initializeNetwork();
void updateNetwork();

// ==================================================
// CONNECTION MANAGEMENT
// ==================================================

bool connectNetwork(
    const String& ssid,
    const String& password
);

void disconnectNetwork();
void clearNetworkSettings();

// ==================================================
// ACCESS POINT MANAGEMENT
// ==================================================

bool startAccessPoint();
void stopAccessPoint();
bool isAccessPointActive();

// ==================================================
// NETWORK INFORMATION
// ==================================================

NetworkState getNetworkState();

bool isNetworkConnected();
bool hasSavedNetwork();

String getNetworkSSID();
String getNetworkIP();
String getAccessPointIP();

int32_t getNetworkRSSI();

const char* getNetworkStatus();