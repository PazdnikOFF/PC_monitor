#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
#include <vector>
#include <map>

struct DisplayPage {
    int             duration_s = 5;
    std::vector<String> rows;   // ключи датчиков для этой страницы
};

struct SensorData {
    float  value = 0.0f;
    String unit;
    String label;
};

class Display {
public:
    void begin();

    // Вывести статические строки (до 4 для LCD, до 4 для OLED)
    void showStatus(const String& line1,
                    const String& line2 = "",
                    const String& line3 = "",
                    const String& line4 = "");

    void showError(const String& msg);

    // Обновить данные датчиков
    void updateSensors(const JsonObject& sensors);

    // Установить страницы листания
    void setPages(const std::vector<DisplayPage>& pages);

    void loop();       // переключение страниц по таймеру
    void nextPage();   // ручное переключение

private:
    std::vector<DisplayPage>       _pages;
    std::map<String, SensorData>   _sensors;
    int           _currentPage = 0;
    unsigned long _pageStart   = 0;
    bool          _staticMode  = false;   // showStatus/showError захватывает экран

    void renderPage(int idx);
    String formatRow(const String& key);

    // Низкоуровневые хелперы
    void clearDisplay();
    void printLine(int row, const String& text);
};
