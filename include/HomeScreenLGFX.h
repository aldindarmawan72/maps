#ifndef HOME_SCREEN_LGFX_H
#define HOME_SCREEN_LGFX_H

#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <time.h>
#include "Config.h"
#include "LVGL_Config.h"

extern int weatherTemp;
extern String weatherDesc;

class HomeScreenLGFX {
public:
  static HomeScreenLGFX& getInstance() {
    static HomeScreenLGFX instance;
    return instance;
  }

  void init() {
    if (_tft != nullptr) {
      return;
    }
    _tft = LVGL_Display::getInstance().getTft();
    if (_tft == nullptr) {
      return;
    }
    COL_BG = _tft->color565(11, 11, 11);
    COL_WHITE = _tft->color565(255, 255, 255);
    COL_ORANGE = _tft->color565(255, 107, 53);
    COL_MUTED = _tft->color565(139, 147, 167);
    COL_BLUE = _tft->color565(59, 130, 246);
    COL_BLUE_DIM = _tft->color565(30, 42, 68);
    COL_GREEN = _tft->color565(34, 197, 94);
    COL_RED = _tft->color565(239, 68, 68);
    COL_GRAY = _tft->color565(58, 63, 75);
  }

  void show() {
    init();
    if (_tft == nullptr || _active) {
      return;
    }
    _active = true;
    _lastHour = -1;
    _lastMin = -1;
    _lastDate = -1;
    _lastBars = -1;
    _lastWifiOk = -1;
    _lastBackendOk = -1;
    _lastTemp = -999;
    _lastDesc = "";
    _lastWifiConnected = false;
    _lastPing = millis() - ConfigHome::BACKEND_PING_MS;
    _tft->fillScreen(COL_BG);
    update();
  }

  void hide() {
    _active = false;
  }

  bool isActive() const {
    return _active;
  }

  void update() {
    if (!_active || _tft == nullptr) {
      return;
    }

    tm t;
    if (getLocalTime(&t, 0)) {
      if (t.tm_hour != _lastHour) {
        drawHour(t.tm_hour);
        _lastHour = t.tm_hour;
      }
      if (t.tm_min != _lastMin) {
        drawMinute(t.tm_min);
        _lastMin = t.tm_min;
      }
      const int dateKey = t.tm_yday * 10 + t.tm_wday;
      if (dateKey != _lastDate) {
        drawDate(t);
        _lastDate = dateKey;
      }
    }

    if (weatherTemp != _lastTemp || weatherDesc != _lastDesc) {
      drawWeather();
      _lastTemp = weatherTemp;
      _lastDesc = weatherDesc;
    }

    const bool wifiOk = WiFi.status() == WL_CONNECTED;
    if (wifiOk && !_lastWifiConnected) {
      _lastPing = millis() - ConfigHome::BACKEND_PING_MS;
    }
    _lastWifiConnected = wifiOk;
    if (!wifiOk) {
      _backendOk = false;
    }
    if (millis() - _lastPing >= ConfigHome::BACKEND_PING_MS) {
      _lastPing = millis();
      pingBackend();
    }

    const int bars = wifiOk ? rssiToBars(WiFi.RSSI()) : 0;
    if (bars != _lastBars) {
      drawSignal(bars);
      _lastBars = bars;
    }

    const int w = wifiOk ? 1 : 0;
    const int b = (wifiOk && _backendOk) ? 1 : 0;
    if (w != _lastWifiOk || b != _lastBackendOk) {
      drawDots(wifiOk, wifiOk && _backendOk);
      _lastWifiOk = w;
      _lastBackendOk = b;
    }
  }

private:
  HomeScreenLGFX() {}

  void drawHour(int h) {
    char buf[3];
    snprintf(buf, sizeof(buf), "%02d", h);
    _tft->fillRect(0, 20, 150, 90, COL_BG);
    _tft->setFont(&fonts::Font8);
    _tft->setTextDatum(top_left);
    _tft->setTextColor(COL_WHITE);
    _tft->drawString(buf, 20, 28);
  }

  void drawMinute(int m) {
    char buf[3];
    snprintf(buf, sizeof(buf), "%02d", m);
    _tft->fillRect(0, 116, 150, 90, COL_BG);
    _tft->setFont(&fonts::Font8);
    _tft->setTextDatum(top_left);
    _tft->setTextColor(COL_ORANGE);
    _tft->drawString(buf, 20, 124);
  }

  void drawDate(const tm& t) {
    static const char* const DAYS[] = {"MIN", "SEN", "SEL", "RAB", "KAM", "JUM", "SAB"};
    static const char* const MONTHS[] = {"JAN", "FEB", "MAR", "APR", "MEI", "JUN",
                                         "JUL", "AGU", "SEP", "OKT", "NOV", "DES"};
    _tft->fillRect(150, 20, 90, 60, COL_BG);
    _tft->setFont(&fonts::Font4);
    _tft->setTextDatum(top_right);
    _tft->setTextColor(COL_WHITE);
    _tft->drawString(DAYS[t.tm_wday], 216, 24);
    _tft->setFont(&fonts::Font2);
    _tft->setTextColor(COL_MUTED);
    char buf[12];
    snprintf(buf, sizeof(buf), "%d %s", t.tm_mday, MONTHS[t.tm_mon]);
    _tft->drawString(buf, 216, 52);
  }

  void drawWeather() {
    _tft->fillRect(150, 96, 90, 70, COL_BG);
    char buf[6];
    snprintf(buf, sizeof(buf), "%d", weatherTemp);
    _tft->setFont(&fonts::Font6);
    _tft->setTextDatum(top_right);
    _tft->setTextColor(COL_WHITE);
    _tft->drawString(buf, 206, 100);
    _tft->drawCircle(211, 106, 3, COL_WHITE);
    _tft->setFont(&fonts::Font2);
    _tft->setTextColor(COL_MUTED);
    _tft->drawString(weatherDesc.c_str(), 216, 146);
  }

  void drawSignal(int bars) {
    static const int x[4] = {172, 184, 196, 208};
    static const int h[4] = {8, 13, 18, 24};
    _tft->fillRect(166, 170, 56, 36, COL_BG);
    for (int i = 0; i < 4; i++) {
      _tft->fillRoundRect(x[i], 200 - h[i], 8, h[i], 2,
                          i < bars ? COL_BLUE : COL_BLUE_DIM);
    }
  }

  void drawDots(bool wifiOk, bool backendOk) {
    _tft->fillRect(186, 210, 36, 20, COL_BG);
    _tft->fillCircle(196, 220, 5, wifiOk ? COL_BLUE : COL_GRAY);
    _tft->fillCircle(212, 220, 5,
                     backendOk ? COL_GREEN : (wifiOk ? COL_RED : COL_GRAY));
  }

  static int rssiToBars(int rssi) {
    if (rssi >= -55) return 4;
    if (rssi >= -65) return 3;
    if (rssi >= -75) return 2;
    return 1;
  }

  void pingBackend() {
    if (WiFi.status() != WL_CONNECTED) {
      _backendOk = false;
      return;
    }
    HTTPClient http;
    http.setConnectTimeout(ConfigHome::BACKEND_TIMEOUT_MS);
    http.setTimeout(ConfigHome::BACKEND_TIMEOUT_MS);
    http.begin(ConfigHome::BACKEND_URL);
    const int code = http.GET();
    _backendOk = (code > 0 && code < 500);
    http.end();
  }

  LGFX* _tft = nullptr;
  bool _active = false;
  uint16_t COL_BG = 0;
  uint16_t COL_WHITE = 0;
  uint16_t COL_ORANGE = 0;
  uint16_t COL_MUTED = 0;
  uint16_t COL_BLUE = 0;
  uint16_t COL_BLUE_DIM = 0;
  uint16_t COL_GREEN = 0;
  uint16_t COL_RED = 0;
  uint16_t COL_GRAY = 0;

  int _lastHour = -1;
  int _lastMin = -1;
  int _lastDate = -1;
  int _lastBars = -1;
  int _lastWifiOk = -1;
  int _lastBackendOk = -1;
  int _lastTemp = -999;
  String _lastDesc;
  bool _backendOk = false;
  bool _lastWifiConnected = false;
  unsigned long _lastPing = 0;
};

#endif
