#pragma once
#include <ESPAsyncWebServer.h>
#include <DNSServer.h>
#include "config.h"

class APPortal {
public:
    void begin(const Config& cfg);
    void loop();       // процессит DNS запросы
    void stop();

    bool   isConfigSaved() const { return _configSaved; }
    Config getNewConfig()  const { return _newConfig; }

private:
    AsyncWebServer _server{80};
    DNSServer      _dns;
    bool           _configSaved = false;
    Config         _newConfig;

    void setupRoutes();
};
