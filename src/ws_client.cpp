#include "ws_client.h"
#include <ArduinoJson.h>

void WSClient::begin(const String& host, int port, Display* display) {
    _display   = display;
    _connected = false;
    _lastData  = 0;

    // Путь /ws/data
    _ws.begin(host, port, "/ws/data");
    _ws.setReconnectInterval(5000);

    _ws.onEvent([this](WStype_t type, uint8_t* payload, size_t length) {
        this->onEvent(type, payload, length);
    });

    Serial.printf("[WS] Connecting to ws://%s:%d/ws/data\n",
                  host.c_str(), port);
}

void WSClient::loop() {
    _ws.loop();
}

void WSClient::disconnect() {
    _ws.disconnect();
    _connected = false;
    Serial.println("[WS] Disconnected by request");
}

// -------------------------------------------------------

void WSClient::onEvent(WStype_t type, uint8_t* payload, size_t length) {
    switch (type) {

        case WStype_CONNECTED:
            _connected = true;
            _lastData  = millis();
            Serial.println("[WS] Connected");
            break;

        case WStype_DISCONNECTED:
            _connected = false;
            Serial.println("[WS] Disconnected");
            break;

        case WStype_TEXT:
            if (payload && length > 0) {
                String msg;
                msg.reserve(length + 1);
                for (size_t i = 0; i < length; i++) msg += (char)payload[i];
                handleMessage(msg);
            }
            break;

        case WStype_ERROR:
            Serial.println("[WS] Error");
            break;

        default:
            break;
    }
}

void WSClient::handleMessage(const String& msg) {
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, msg);
    if (err) {
        Serial.printf("[WS] JSON parse error: %s\n", err.c_str());
        return;
    }

    // Ожидаемый формат: {"timestamp": ..., "sensors": {...}}
    if (!doc["sensors"].is<JsonObject>()) {
        Serial.println("[WS] No 'sensors' object in message");
        return;
    }

    JsonObject sensors = doc["sensors"].as<JsonObject>();
    _lastData = millis();

    if (_display) {
        _display->updateSensors(sensors);
    }

    // Дефолтные страницы строим из полученных ключей (если не заданы снаружи)
    // Можно было бы строить здесь, но этим управляет main.cpp
}
