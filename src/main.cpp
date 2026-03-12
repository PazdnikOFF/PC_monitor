#include <Arduino.h>
#include <LittleFS.h>
#include <ESP8266WiFi.h>

#include "config.h"
#include "binding.h"
#include "display.h"
#include "wifi_manager.h"
#include "ap_portal.h"
#include "beacon.h"
#include "ws_client.h"

// ============================================================
//  Состояния конечного автомата
// ============================================================

enum class AppState {
    INIT,
    AP_MODE,          // поднять AP + captive portal
    WIFI_CONNECTING,  // подключение к WiFi
    RUNNING,          // нормальная работа: beacon + WebSocket
    WIFI_LOST         // потеря WiFi, ждём 30с потом → AP_MODE
};

// ============================================================
//  Глобальные объекты
// ============================================================

static Config       cfg;
static BindingInfo  binding;
static Display      display;
static WiFiManager  wifiMgr;
static APPortal     apPortal;
static BeaconService beacon;
static WSClient     wsClient;

static AppState     appState  = AppState::INIT;
static unsigned long wifiLostAt = 0;

// ============================================================
//  Кнопка (D3 = GPIO0)
// ============================================================

static const int BUTTON_PIN = 0;          // D3 на NodeMCU = GPIO0

static unsigned long btnPressedAt = 0;
static bool          btnWasDown   = false;

static void handleButton() {
    bool down = (digitalRead(BUTTON_PIN) == LOW);

    if (down && !btnWasDown) {
        btnPressedAt = millis();
        btnWasDown   = true;
    } else if (!down && btnWasDown) {
        unsigned long held = millis() - btnPressedAt;
        btnWasDown = false;

        if (held >= 5000) {
            // Долгое нажатие — сброс конфига + переход в AP
            Serial.println("[BTN] Long press: reset config → AP_MODE");
            ConfigManager::reset();
            BindingManager::clear();
            beacon.stop();
            wsClient.disconnect();
            wifiMgr.loop(); // финальный тик
            WiFi.disconnect();
            delay(200);
            apPortal.begin(cfg);
            display.showStatus("Factory Reset", "AP: " + cfg.ap_ssid, cfg.ap_pass, "192.168.4.1");
            appState = AppState::AP_MODE;
        } else if (held >= 50) {
            // Короткое нажатие — переключить страницу
            display.nextPage();
        }
    }
}

// ============================================================
//  Дефолтные страницы дисплея из ключей датчиков
// ============================================================

static void setupDefaultPages() {
    // Типичные ключи от сервера мониторинга ПК.
    // Разбиваем по 4 датчика на страницу.
    std::vector<DisplayPage> pages;

    DisplayPage p1;
    p1.duration_s = 5;
    p1.rows = {"cpu_temp", "cpu_load", "gpu_temp", "gpu_load"};
    pages.push_back(p1);

    DisplayPage p2;
    p2.duration_s = 5;
    p2.rows = {"ram_used", "ram_total", "cpu_freq", "gpu_freq"};
    pages.push_back(p2);

    DisplayPage p3;
    p3.duration_s = 5;
    p3.rows = {"fan_cpu", "fan_case", "disk_read", "disk_write"};
    pages.push_back(p3);

    display.setPages(pages);
}

// ============================================================
//  Переход в состояние RUNNING
// ============================================================

static void enterRunning() {
    Serial.println("[App] → RUNNING");
    beacon.begin(cfg, binding);
    wsClient.begin(cfg.server_ip, cfg.server_port, &display);
    setupDefaultPages();
    display.showStatus("Connected!", WiFi.localIP().toString(),
                       binding.bound ? ("PC: " + binding.pc_name) : "Not bound", "");
    appState = AppState::RUNNING;
}

// ============================================================
//  setup
// ============================================================

void setup() {
    Serial.begin(115200);
    delay(100);
    Serial.println("\n\n[App] PC Monitor ESP8266 starting...");

    pinMode(BUTTON_PIN, INPUT_PULLUP);

    // Файловая система
    if (!LittleFS.begin()) {
        Serial.println("[App] LittleFS mount FAILED — trying to format");
        LittleFS.format();
        LittleFS.begin();
    }

    ConfigManager::load(cfg);
    BindingManager::load(binding);

    display.begin();
    display.showStatus("PC Monitor", "v1.0.0", "Starting...", "");

    if (cfg.wifi_ssid.isEmpty()) {
        Serial.println("[App] No WiFi config → AP_MODE");
        display.showStatus("Setup Mode", "AP: " + cfg.ap_ssid, cfg.ap_pass, "192.168.4.1");
        apPortal.begin(cfg);
        appState = AppState::AP_MODE;
    } else {
        Serial.println("[App] WiFi configured → WIFI_CONNECTING");
        display.showStatus("Connecting...", cfg.wifi_ssid, "", "");
        wifiMgr.begin(cfg);
        appState = AppState::WIFI_CONNECTING;
    }
}

// ============================================================
//  loop
// ============================================================

void loop() {
    handleButton();

    switch (appState) {

        // ---- AP_MODE ----------------------------------------
        case AppState::AP_MODE: {
            apPortal.loop();

            if (apPortal.isConfigSaved()) {
                cfg = apPortal.getNewConfig();
                apPortal.stop();
                delay(100);

                display.showStatus("Connecting...", cfg.wifi_ssid, "", "");
                WiFi.mode(WIFI_STA);
                wifiMgr.begin(cfg);
                appState = AppState::WIFI_CONNECTING;
            }
            break;
        }

        // ---- WIFI_CONNECTING ---------------------------------
        case AppState::WIFI_CONNECTING: {
            wifiMgr.loop();

            if (wifiMgr.isConnected()) {
                enterRunning();
            } else if (wifiMgr.state() == WifiConnState::FAILED) {
                Serial.println("[App] WiFi failed → AP_MODE");
                display.showStatus("WiFi Failed", "Setup Mode", cfg.ap_ssid, "192.168.4.1");
                apPortal.begin(cfg);
                appState = AppState::AP_MODE;
            }
            break;
        }

        // ---- RUNNING -----------------------------------------
        case AppState::RUNNING: {
            wifiMgr.loop();
            beacon.loop();
            wsClient.loop();
            display.loop();

            // Потеря WiFi
            if (!wifiMgr.isConnected()) {
                wifiLostAt = millis();
                beacon.stop();
                wsClient.disconnect();
                display.showError("WiFi Lost");
                Serial.println("[App] WiFi lost → WIFI_LOST");
                appState = AppState::WIFI_LOST;
                break;
            }

            // Нет данных от сервера более 10 с
            if (wsClient.lastDataAt() > 0 &&
                millis() - wsClient.lastDataAt() > 10000) {
                display.showError("No server data");
            }
            break;
        }

        // ---- WIFI_LOST ---------------------------------------
        case AppState::WIFI_LOST: {
            wifiMgr.loop();

            // Вдруг переподключился
            if (wifiMgr.isConnected()) {
                enterRunning();
                break;
            }

            // Ждём 30 с, затем → AP_MODE
            if (millis() - wifiLostAt >= 30000) {
                Serial.println("[App] WiFi lost 30s → AP_MODE");
                WiFi.disconnect();
                delay(100);
                display.showStatus("Setup Mode", "AP: " + cfg.ap_ssid, cfg.ap_pass, "192.168.4.1");
                apPortal.begin(cfg);
                appState = AppState::AP_MODE;
            }
            break;
        }

        default:
            break;
    }

    yield();
}
