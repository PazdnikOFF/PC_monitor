#include "beacon.h"
#include <WiFiUdp.h>
#include <ArduinoJson.h>
#include <ESP8266WiFi.h>

static WiFiUDP _udp;

// ---- Определение типа дисплея ----
#if defined(DISPLAY_LCD)
  static const char* DISPLAY_TYPE = "LCD 20x4";
#elif defined(DISPLAY_OLED)
  static const char* DISPLAY_TYPE = "OLED 128x64";
#elif defined(DISPLAY_U8G2)
  static const char* DISPLAY_TYPE = "U8g2 SSD1306 128x64";
#else
  static const char* DISPLAY_TYPE = "None";
#endif

static const char* FIRMWARE_VER = "1.0.0";

// -------------------------------------------------------

void BeaconService::begin(const Config& cfg, const BindingInfo& binding) {
    _cfg     = cfg;
    _binding = binding;

    // MAC как строка AA:BB:CC:DD:EE:FF
    uint8_t mac[6];
    WiFi.macAddress(mac);
    char macBuf[18];
    snprintf(macBuf, sizeof(macBuf), "%02X:%02X:%02X:%02X:%02X:%02X",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    _macStr = String(macBuf);

    // device_id = esp8266_ + последние 6 символов MAC (без двоеточий)
    char idBuf[16];
    snprintf(idBuf, sizeof(idBuf), "esp8266_%02X%02X%02X",
             mac[3], mac[4], mac[5]);
    _deviceId = String(idBuf);

    _udp.begin(UDP_PORT);
    _active  = true;
    _lastSend = 0;   // отправить сразу

    Serial.printf("[Beacon] Started. DeviceID=%s MAC=%s\n",
                  _deviceId.c_str(), _macStr.c_str());
}

void BeaconService::loop() {
    if (!_active) return;

    processIncoming();

    unsigned long now = millis();
    if (now - _lastSend >= INTERVAL) {
        sendBeacon();
        _lastSend = now;
    }
}

void BeaconService::stop() {
    _active = false;
    _udp.stop();
    Serial.println("[Beacon] Stopped");
}

void BeaconService::updateBinding(const BindingInfo& binding) {
    _binding = binding;
}

// -------------------------------------------------------

void BeaconService::sendBeacon() {
    JsonDocument doc;
    doc["type"]         = "pc_monitor_beacon";
    doc["device_id"]    = _deviceId;
    doc["mac"]          = _macStr;
    doc["display"]      = DISPLAY_TYPE;
    doc["firmware"]     = FIRMWARE_VER;
    doc["bound_to"]     = _binding.bound ? _binding.pc_name : "";
    doc["bound_pc_id"]  = _binding.bound ? _binding.pc_id   : "";

    String payload;
    serializeJson(doc, payload);

    _udp.beginPacketMulticast(IPAddress(255,255,255,255), UDP_PORT, WiFi.localIP());
    _udp.write(payload.c_str(), payload.length());
    _udp.endPacket();

    Serial.printf("[Beacon] Sent: %s\n", payload.c_str());
}

void BeaconService::processIncoming() {
    int size = _udp.parsePacket();
    if (size <= 0) return;

    char buf[512];
    int len = _udp.read(buf, sizeof(buf) - 1);
    if (len <= 0) return;
    buf[len] = '\0';

    IPAddress remoteIP   = _udp.remoteIP();
    uint16_t  remotePort = _udp.remotePort();

    handlePacket(String(buf), remoteIP, remotePort);
}

void BeaconService::handlePacket(const String& json, const IPAddress& remoteIP, uint16_t remotePort) {
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, json);
    if (err) return;

    const char* type = doc["type"] | "";
    Serial.printf("[Beacon] Incoming type=%s from %s\n", type, remoteIP.toString().c_str());

    if (strcmp(type, "discover_request") == 0) {
        // Ответить beacon немедленно
        sendBeacon();

    } else if (strcmp(type, "bind") == 0 || strcmp(type, "rebind") == 0) {
        const char* pc_id   = doc["pc_id"]   | "";
        const char* pc_name = doc["pc_name"] | "";

        if (strlen(pc_id) == 0) {
            Serial.println("[Beacon] bind: missing pc_id");
            return;
        }

        // При bind — не перезаписывать если уже привязан (rebind всегда перезаписывает)
        if (strcmp(type, "bind") == 0 && _binding.bound) {
            Serial.println("[Beacon] Already bound, ignoring bind (use rebind)");
            return;
        }

        _binding.bound    = true;
        _binding.pc_id    = String(pc_id);
        _binding.pc_name  = String(pc_name);
        _binding.bound_at = millis();
        BindingManager::save(_binding);

        Serial.printf("[Beacon] %s to pc_id=%s name=%s\n", type, pc_id, pc_name);
        sendBeacon();   // подтвердить

    } else if (strcmp(type, "unbind") == 0) {
        _binding.bound    = false;
        _binding.pc_id    = "";
        _binding.pc_name  = "";
        _binding.bound_at = 0;
        BindingManager::clear();

        Serial.println("[Beacon] Unbound");
        sendBeacon();
    }
}
