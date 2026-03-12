#include "config.h"
#include <LittleFS.h>
#include <ArduinoJson.h>

static const char* CONFIG_PATH = "/config.json";

bool ConfigManager::load(Config& cfg) {
    if (!LittleFS.exists(CONFIG_PATH)) {
        Serial.println("[Config] File not found, using defaults");
        cfg.ap_ssid    = "PC-Monitor";
        cfg.ap_pass    = "12345678";
        cfg.server_port = 8080;
        return false;
    }

    File f = LittleFS.open(CONFIG_PATH, "r");
    if (!f) {
        Serial.println("[Config] Failed to open config.json");
        return false;
    }

    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, f);
    f.close();

    if (err) {
        Serial.printf("[Config] JSON parse error: %s\n", err.c_str());
        return false;
    }

    cfg.wifi_ssid   = doc["wifi_ssid"]   | "";
    cfg.wifi_pass   = doc["wifi_pass"]   | "";
    cfg.server_ip   = doc["server_ip"]   | "";
    cfg.server_port = doc["server_port"] | 8080;
    cfg.ap_ssid     = doc["ap_ssid"]     | "PC-Monitor";
    cfg.ap_pass     = doc["ap_pass"]     | "12345678";

    Serial.printf("[Config] Loaded: ssid=%s ip=%s port=%d\n",
        cfg.wifi_ssid.c_str(), cfg.server_ip.c_str(), cfg.server_port);
    return true;
}

bool ConfigManager::save(const Config& cfg) {
    File f = LittleFS.open(CONFIG_PATH, "w");
    if (!f) {
        Serial.println("[Config] Failed to open config.json for writing");
        return false;
    }

    JsonDocument doc;
    doc["wifi_ssid"]   = cfg.wifi_ssid;
    doc["wifi_pass"]   = cfg.wifi_pass;
    doc["server_ip"]   = cfg.server_ip;
    doc["server_port"] = cfg.server_port;
    doc["ap_ssid"]     = cfg.ap_ssid;
    doc["ap_pass"]     = cfg.ap_pass;

    serializeJson(doc, f);
    f.close();

    Serial.println("[Config] Saved");
    return true;
}

void ConfigManager::reset() {
    if (LittleFS.exists(CONFIG_PATH)) {
        LittleFS.remove(CONFIG_PATH);
        Serial.println("[Config] Reset");
    }
}
