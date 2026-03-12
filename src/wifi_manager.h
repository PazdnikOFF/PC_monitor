#pragma once
#include <Arduino.h>
#include "config.h"

enum class WifiConnState {
    DISCONNECTED,
    CONNECTING,
    CONNECTED,
    FAILED
};

class WiFiManager {
public:
    void begin(const Config& cfg);
    void loop();
    WifiConnState state()       const { return _state; }
    bool          isConnected() const { return _state == WifiConnState::CONNECTED; }
    unsigned long disconnectedSince() const;

private:
    WifiConnState _state          = WifiConnState::DISCONNECTED;
    unsigned long _connectStart   = 0;
    unsigned long _disconnectedAt = 0;
    Config        _cfg;

    static const unsigned long CONNECT_TIMEOUT = 10000;  // мс

    void tryConnect();
};
