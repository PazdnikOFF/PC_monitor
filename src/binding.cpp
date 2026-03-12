#include "binding.h"
#include <LittleFS.h>
#include <ArduinoJson.h>

static const char* BINDING_PATH = "/binding.json";

bool BindingManager::load(BindingInfo& info) {
    if (!LittleFS.exists(BINDING_PATH)) {
        Serial.println("[Binding] File not found, device unbound");
        info.bound = false;
        return false;
    }

    File f = LittleFS.open(BINDING_PATH, "r");
    if (!f) {
        Serial.println("[Binding] Failed to open binding.json");
        return false;
    }

    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, f);
    f.close();

    if (err) {
        Serial.printf("[Binding] JSON parse error: %s\n", err.c_str());
        return false;
    }

    info.bound    = doc["bound"]    | false;
    info.pc_id    = doc["pc_id"]    | "";
    info.pc_name  = doc["pc_name"]  | "";
    info.bound_at = doc["bound_at"] | (unsigned long)0;

    if (info.bound) {
        Serial.printf("[Binding] Bound to: %s (%s)\n",
            info.pc_name.c_str(), info.pc_id.c_str());
    } else {
        Serial.println("[Binding] Not bound");
    }
    return true;
}

bool BindingManager::save(const BindingInfo& info) {
    File f = LittleFS.open(BINDING_PATH, "w");
    if (!f) {
        Serial.println("[Binding] Failed to open binding.json for writing");
        return false;
    }

    JsonDocument doc;
    doc["bound"]    = info.bound;
    doc["pc_id"]    = info.pc_id;
    doc["pc_name"]  = info.pc_name;
    doc["bound_at"] = info.bound_at;

    serializeJson(doc, f);
    f.close();

    Serial.printf("[Binding] Saved: bound=%d pc=%s\n", info.bound, info.pc_id.c_str());
    return true;
}

void BindingManager::clear() {
    BindingInfo empty;
    empty.bound    = false;
    empty.pc_id    = "";
    empty.pc_name  = "";
    empty.bound_at = 0;
    save(empty);
    Serial.println("[Binding] Cleared");
}
