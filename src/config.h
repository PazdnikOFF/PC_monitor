#pragma once
#include <Arduino.h>

struct Config {
    String wifi_ssid;
    String wifi_pass;
    String server_ip;
    int    server_port = 8080;
    String ap_ssid     = "PC-Monitor";
    String ap_pass     = "12345678";
};

class ConfigManager {
public:
    static bool load(Config& cfg);
    static bool save(const Config& cfg);
    static void reset();
};
