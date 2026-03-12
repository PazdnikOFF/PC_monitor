#include "ap_portal.h"
#include "binding.h"
#include <LittleFS.h>
#include <ArduinoJson.h>
#include <ESP8266WiFi.h>

static const IPAddress AP_IP(192, 168, 4, 1);
static const IPAddress AP_MASK(255, 255, 255, 0);

void APPortal::begin(const Config& cfg) {
    _configSaved = false;

    // Поднять точку доступа
    WiFi.mode(WIFI_AP);
    WiFi.softAPConfig(AP_IP, AP_IP, AP_MASK);
    WiFi.softAP(cfg.ap_ssid.c_str(), cfg.ap_pass.c_str());

    Serial.printf("[APPortal] AP started: SSID=%s IP=%s\n",
                  cfg.ap_ssid.c_str(), AP_IP.toString().c_str());

    // DNS: все запросы → 192.168.4.1 (captive portal)
    _dns.start(53, "*", AP_IP);

    setupRoutes();
    _server.begin();
    Serial.println("[APPortal] Web server started");
}

void APPortal::loop() {
    _dns.processNextRequest();
}

void APPortal::stop() {
    _dns.stop();
    _server.end();
    WiFi.softAPdisconnect(true);
    Serial.println("[APPortal] Stopped");
}

void APPortal::setupRoutes() {

    // GET / → index.html
    _server.on("/", HTTP_GET, [](AsyncWebServerRequest* req) {
        if (LittleFS.exists("/index.html")) {
            req->send(LittleFS, "/index.html", "text/html");
        } else {
            req->send(200, "text/html",
                "<h2>PC Monitor</h2><p>index.html not found in LittleFS</p>");
        }
    });

    // Captive portal redirect для всех неизвестных хостов
    _server.onNotFound([](AsyncWebServerRequest* req) {
        req->redirect("http://192.168.4.1/");
    });

    // GET /scan → JSON список WiFi сетей
    _server.on("/scan", HTTP_GET, [](AsyncWebServerRequest* req) {
        int n = WiFi.scanComplete();
        if (n == WIFI_SCAN_FAILED || n < 0) {
            WiFi.scanNetworks(true);   // async
            req->send(200, "application/json", "[]");
            return;
        }

        JsonDocument doc;
        JsonArray arr = doc.to<JsonArray>();
        for (int i = 0; i < n; i++) {
            JsonObject obj = arr.add<JsonObject>();
            obj["ssid"] = WiFi.SSID(i);
            obj["rssi"] = WiFi.RSSI(i);
            obj["enc"]  = (WiFi.encryptionType(i) != ENC_TYPE_NONE);
        }
        WiFi.scanDelete();
        WiFi.scanNetworks(true);   // запустить следующее сканирование

        String out;
        serializeJson(doc, out);
        req->send(200, "application/json", out);
    });

    // GET /status → текущий статус
    _server.on("/status", HTTP_GET, [](AsyncWebServerRequest* req) {
        BindingInfo info;
        BindingManager::load(info);

        JsonDocument doc;
        doc["bound"]    = info.bound;
        doc["pc_id"]    = info.pc_id;
        doc["pc_name"]  = info.pc_name;

        String out;
        serializeJson(doc, out);
        req->send(200, "application/json", out);
    });

    // POST /save → сохранить настройки
    _server.on("/save", HTTP_POST, [this](AsyncWebServerRequest* req) {
        Config newCfg;

        if (req->hasParam("wifi_ssid", true))
            newCfg.wifi_ssid = req->getParam("wifi_ssid", true)->value();
        if (req->hasParam("wifi_pass", true))
            newCfg.wifi_pass = req->getParam("wifi_pass", true)->value();
        if (req->hasParam("server_ip", true))
            newCfg.server_ip = req->getParam("server_ip", true)->value();
        if (req->hasParam("server_port", true))
            newCfg.server_port = req->getParam("server_port", true)->value().toInt();

        // AP credentials оставляем как есть
        newCfg.ap_ssid = "PC-Monitor";
        newCfg.ap_pass = "12345678";

        if (newCfg.wifi_ssid.isEmpty()) {
            req->send(200, "application/json", "{\"ok\":false,\"error\":\"wifi_ssid is empty\"}");
            return;
        }
        if (newCfg.server_ip.isEmpty()) {
            req->send(200, "application/json", "{\"ok\":false,\"error\":\"server_ip is empty\"}");
            return;
        }

        if (ConfigManager::save(newCfg)) {
            _newConfig    = newCfg;
            _configSaved  = true;
            req->send(200, "application/json", "{\"ok\":true}");
            Serial.println("[APPortal] Config saved via portal");
        } else {
            req->send(200, "application/json", "{\"ok\":false,\"error\":\"write failed\"}");
        }
    });

    // Запустить первое сканирование
    WiFi.scanNetworks(true);
}
