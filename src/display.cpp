#include "display.h"

// ============================================================
//  Подключение библиотек в зависимости от типа дисплея
// ============================================================

#if defined(DISPLAY_LCD)
    #include <LiquidCrystal_I2C.h>
    static LiquidCrystal_I2C lcd(0x27, 20, 4);
    static const int LCD_COLS = 20;
    static const int LCD_ROWS = 4;

#elif defined(DISPLAY_OLED)
    #include <Adafruit_GFX.h>
    #include <Adafruit_SSD1306.h>
    static const int OLED_W   = 128;
    static const int OLED_H   = 64;
    static const int OLED_LINE_H = 12;   // пикселей на строку (4 строки)
    static Adafruit_SSD1306 oled(OLED_W, OLED_H, &Wire, -1);

#elif defined(DISPLAY_U8G2)
    #include <U8g2lib.h>
    #ifdef U8X8_HAVE_HW_I2C
        #include <Wire.h>
    #endif
    static U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);
    static const int U8G2_LINE_H = 13;  // пикселей на строку (шрифт 10px + отступ)
    static const int U8G2_COLS   = 21;  // ~21 символ в строке при font_6x10

#else
    #warning "No display type defined. Define DISPLAY_LCD, DISPLAY_OLED or DISPLAY_U8G2."
#endif

// ============================================================

void Display::begin() {
#if defined(DISPLAY_LCD)
    lcd.init();
    lcd.backlight();
    lcd.clear();
    Serial.println("[Display] LCD 20x4 init OK");

#elif defined(DISPLAY_OLED)
    Wire.begin();
    if (!oled.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
        Serial.println("[Display] OLED SSD1306 init FAILED");
        return;
    }
    oled.clearDisplay();
    oled.display();
    Serial.println("[Display] OLED 128x64 init OK");

#elif defined(DISPLAY_U8G2)
    u8g2.begin();
    u8g2.clearBuffer();
    u8g2.sendBuffer();
    Serial.println("[Display] U8g2 SSD1306 128x64 init OK");
#endif

    _pageStart = millis();
}

// ============================================================
//  Низкоуровневые хелперы
// ============================================================

void Display::clearDisplay() {
#if defined(DISPLAY_LCD)
    lcd.clear();
#elif defined(DISPLAY_OLED)
    oled.clearDisplay();
#elif defined(DISPLAY_U8G2)
    u8g2.clearBuffer();
    u8g2.sendBuffer();
#endif
}

// row: 0-based
void Display::printLine(int row, const String& text) {
#if defined(DISPLAY_LCD)
    // Дополнить пробелами до 20 символов, чтобы затереть хвост
    String padded = text;
    while ((int)padded.length() < LCD_COLS) padded += ' ';
    padded = padded.substring(0, LCD_COLS);
    lcd.setCursor(0, row);
    lcd.print(padded);

#elif defined(DISPLAY_OLED)
    int y = row * OLED_LINE_H;
    // Стереть строку
    oled.fillRect(0, y, OLED_W, OLED_LINE_H, SSD1306_BLACK);
    oled.setTextSize(1);
    oled.setTextColor(SSD1306_WHITE);
    oled.setCursor(0, y + 2);
    oled.print(text.substring(0, 21));  // ~21 символ при textSize=1
    oled.display();

#elif defined(DISPLAY_U8G2)
    // U8g2 использует полный frame buffer — стереть строку и нарисовать заново
    int y = row * U8G2_LINE_H;
    u8g2.setDrawColor(0);
    u8g2.drawBox(0, y, 128, U8G2_LINE_H);
    u8g2.setDrawColor(1);
    u8g2.setFont(u8g2_font_6x10_tf);
    u8g2.drawStr(0, y + U8G2_LINE_H - 2, text.substring(0, U8G2_COLS).c_str());
    u8g2.sendBuffer();
#endif
}

// ============================================================

void Display::showStatus(const String& l1, const String& l2,
                          const String& l3, const String& l4) {
    _staticMode = true;
    clearDisplay();
    printLine(0, l1);
    printLine(1, l2);
    printLine(2, l3);
    printLine(3, l4);
}

void Display::showError(const String& msg) {
    _staticMode = true;
    clearDisplay();
    printLine(0, "!!! ERROR !!!");
    // Разбить msg на строки по 20 символов
    int len = msg.length();
    int row = 1;
    for (int i = 0; i < len && row < 4; i += 20, row++) {
        printLine(row, msg.substring(i, i + 20));
    }
}

void Display::updateSensors(const JsonObject& sensors) {
    for (JsonPair kv : sensors) {
        String key = kv.key().c_str();
        JsonObject sd = kv.value().as<JsonObject>();
        if (sd.isNull()) continue;

        SensorData d;
        d.value = sd["value"] | 0.0f;
        d.unit  = sd["unit"]  | "";
        d.label = sd["label"] | key;
        _sensors[key] = d;
    }
    _staticMode = false;
}

void Display::setPages(const std::vector<DisplayPage>& pages) {
    _pages       = pages;
    _currentPage = 0;
    _pageStart   = millis();
    _staticMode  = false;
}

void Display::nextPage() {
    if (_pages.empty()) return;
    _currentPage = (_currentPage + 1) % _pages.size();
    _pageStart   = millis();
    _staticMode  = false;
    renderPage(_currentPage);
}

void Display::loop() {
    if (_staticMode || _pages.empty()) return;

    const DisplayPage& page = _pages[_currentPage];
    unsigned long elapsed = (millis() - _pageStart) / 1000UL;

    if ((int)elapsed >= page.duration_s) {
        _currentPage = (_currentPage + 1) % _pages.size();
        _pageStart   = millis();
        renderPage(_currentPage);
    }
}

// ============================================================

String Display::formatRow(const String& key) {
    auto it = _sensors.find(key);
    if (it == _sensors.end()) {
        return key + ": N/A";
    }
    const SensorData& d = it->second;

    // Пример: "CPU Temp: 65.2 C"
    String label = d.label;
    if (label.length() > 10) label = label.substring(0, 10);

    char vbuf[8];
    dtostrf(d.value, 1, 1, vbuf);   // 1 знак после точки

    String row = label + ": " + String(vbuf);
    if (d.unit.length() > 0) row += " " + d.unit;
    return row;
}

void Display::renderPage(int idx) {
    if (idx < 0 || idx >= (int)_pages.size()) return;
    const DisplayPage& page = _pages[idx];

    clearDisplay();
    for (int row = 0; row < 4 && row < (int)page.rows.size(); row++) {
        printLine(row, formatRow(page.rows[row]));
    }
}
