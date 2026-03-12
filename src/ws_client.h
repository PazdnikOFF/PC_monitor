#pragma once
#include <WebSocketsClient.h>
#include <ArduinoJson.h>
#include "display.h"

class WSClient {
public:
    void begin(const String& host, int port, Display* display);
    void loop();
    bool          isConnected() const { return _connected; }
    unsigned long lastDataAt()  const { return _lastData; }
    void disconnect();

private:
    WebSocketsClient _ws;
    bool          _connected = false;
    unsigned long _lastData  = 0;
    Display*      _display   = nullptr;

    void onEvent(WStype_t type, uint8_t* payload, size_t length);
    void handleMessage(const String& msg);
};
