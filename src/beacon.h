#pragma once
#include <Arduino.h>
#include <ESP8266WiFi.h>
#include "config.h"
#include "binding.h"

class BeaconService {
public:
    void begin(const Config& cfg, const BindingInfo& binding);
    void loop();                              // вызывать из loop(), рассылает beacon каждые 5 с
    void stop();
    void updateBinding(const BindingInfo& binding);

private:
    unsigned long _lastSend  = 0;
    Config        _cfg;
    BindingInfo   _binding;
    bool          _active    = false;

    static const uint16_t UDP_PORT  = 45454;
    static const uint32_t INTERVAL  = 5000;  // мс

    String _deviceId;   // "esp8266_XXXXXX"
    String _macStr;     // "AA:BB:CC:DD:EE:FF"

    void sendBeacon();
    void processIncoming();
    void handlePacket(const String& json, const IPAddress& remoteIP, uint16_t remotePort);
};
