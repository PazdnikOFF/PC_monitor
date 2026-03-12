#include "wifi_manager.h"
#include <ESP8266WiFi.h>

void WiFiManager::begin(const Config& cfg) {
    _cfg   = cfg;
    _state = WifiConnState::DISCONNECTED;
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(false);   // управляем вручную
    tryConnect();
}

void WiFiManager::loop() {
    switch (_state) {

        case WifiConnState::CONNECTING: {
            if (WiFi.status() == WL_CONNECTED) {
                _state = WifiConnState::CONNECTED;
                Serial.printf("[WiFi] Connected! IP: %s\n",
                              WiFi.localIP().toString().c_str());
            } else if (millis() - _connectStart >= CONNECT_TIMEOUT) {
                _state        = WifiConnState::FAILED;
                _disconnectedAt = millis();
                WiFi.disconnect();
                Serial.println("[WiFi] Connection timeout");
            }
            break;
        }

        case WifiConnState::CONNECTED: {
            if (WiFi.status() != WL_CONNECTED) {
                _state          = WifiConnState::DISCONNECTED;
                _disconnectedAt = millis();
                Serial.println("[WiFi] Lost connection");
            }
            break;
        }

        case WifiConnState::FAILED:
        case WifiConnState::DISCONNECTED:
            // Внешняя логика решает, что делать дальше
            break;
    }
}

unsigned long WiFiManager::disconnectedSince() const {
    return _disconnectedAt;
}

void WiFiManager::tryConnect() {
    if (_cfg.wifi_ssid.isEmpty()) {
        Serial.println("[WiFi] No SSID configured");
        _state          = WifiConnState::FAILED;
        _disconnectedAt = millis();
        return;
    }

    Serial.printf("[WiFi] Connecting to %s ...\n", _cfg.wifi_ssid.c_str());
    WiFi.begin(_cfg.wifi_ssid.c_str(), _cfg.wifi_pass.c_str());
    _state        = WifiConnState::CONNECTING;
    _connectStart = millis();
}
