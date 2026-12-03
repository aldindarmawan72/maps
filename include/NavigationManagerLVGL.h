#ifndef NAVIGATION_MANAGER_LVGL_H
#define NAVIGATION_MANAGER_LVGL_H

#include <Arduino.h>
#include "Config.h"
#include "LVGL_Config.h"
#include "NavigationScreenLVGL.h"
#include "BLEStatusOverlay.h"
#include "ChronosTypes.h"
#include "ChronosManager.h" // Menambahkan ChronosManager untuk mengelola koneksi BLE
#include "ESP32Time.h"

// ===== NAVIGATION MODE =====
enum class NavigationMode {
  NAV_DISABLED,   // Matikan petunjuk arah
  BACKGROUND,     // Berjalan di latar belakang (menampilkan notifikasi kecil saat ada belokan)
  FULLSCREEN      // Mode petunjuk arah layar penuh
};

// ===== PENGELOLAAN PETUNJUK ARAH =====
class NavigationManagerLVGL {
private:
  NavigationMode _navMode = NavigationMode::NAV_DISABLED;
  unsigned long _lastUpdateTime = 0;
  uint32_t _lastIconVersion = 0;
  bool _needRedraw = false;
  bool _alertActive = false;
  unsigned long _alertStartTime = 0;
  static constexpr unsigned long ALERT_DURATION = 3000; // 3 detik
  LVGL_Display* _display = nullptr;
  ESP32Time* _time = nullptr;
  lv_obj_t* _blankScreen = nullptr;
  bool _displaySuspended = false;
  bool _homeMode = false;
  
  // Data petunjuk arah yang tersimpan untuk membandingkan perubahan
  AppNavigation _navData;
  
  // Objek NavigationScreenLVGL
  NavigationScreenLVGL* _navScreen = nullptr;

  static float parseDistanceMeters(const String& value) {
    String text = value;
    text.trim();
    text.toLowerCase();
    text.replace(",", ".");
    if (text.length() == 0) {
      return -1.0f;
    }

    float scale = 1.0f;
    int cut = -1;
    if (text.indexOf("km") >= 0) {
      scale = 1000.0f;
      cut = text.indexOf("km");
    } else if (text.indexOf("mi") >= 0) {
      scale = 1609.344f;
      cut = text.indexOf("mi");
    } else if (text.indexOf("ft") >= 0) {
      scale = 0.3048f;
      cut = text.indexOf("ft");
    } else if (text.indexOf("m") >= 0) {
      scale = 1.0f;
      cut = text.indexOf("m");
    }

    if (cut >= 0) {
      text = text.substring(0, cut);
    }
    text.trim();
    float amount = text.toFloat();
    if (amount <= 0.0f) {
      return -1.0f;
    }
    return amount * scale;
  }
  
public:
  // Mengizinkan akses Chronos dari luar (untuk memulai ulang iklan)
  ChronosManager& getChronos() { return ChronosManager::getInstance(); }

public:
  NavigationManagerLVGL() {
    // Initialize navigation data with default values
    _navData.active = false;
    _navData.eta = "";
    _navData.title = "";
    _navData.duration = "";
    _navData.distance = "";
    _navData.speed = "";
    _navData.directions = "";
    _navData.hasIcon = false;
    _navData.isNavigation = false;
    _navData.iconCRC = 0xFFFFFFFF;
    
    // Inisialisasi ESP32Time
    _time = new ESP32Time();
  }
  
  ~NavigationManagerLVGL() {
    if (_navScreen) {
      delete _navScreen;
      _navScreen = nullptr;
    }
    
    if (_time) {
      delete _time;
      _time = nullptr;
    }

    if (_blankScreen != nullptr) {
      lv_obj_del(_blankScreen);
      _blankScreen = nullptr;
    }
  }
  
  void init(LVGL_Display* display) {
    _display = display;
    
    // Inisialisasi NavigationScreen LVGL
    _navScreen = new NavigationScreenLVGL();
    _navScreen->create();
    
    // Inisialisasi Chronos Manager
    if (Config::NAVIGATION_ENABLED) {
      ChronosManager::getInstance().init(display->getTft());
      
      Serial.println("Navigation Manager initialized with LVGL");
      
      // Mulai dalam mode latar belakang
      _navMode = NavigationMode::BACKGROUND;
    }
  }
  
  void update() {
    // Memperbarui display LVGL
    if (_display) {
      _display->update();
    }
    
    // Memperbarui Chronos Manager
    ChronosManager::getInstance().update();

    if (_displaySuspended) {
      return;
    }
    
    // Memeriksa status koneksi BLE
    static bool lastConnectedState = false;
    bool currentConnectedState = ChronosManager::getInstance().isConnected();
    
    // Jika status koneksi berubah
    if (lastConnectedState != currentConnectedState) {
      lastConnectedState = currentConnectedState;
      
      // Jika baru terhubung, otomatis beralih ke mode FULLSCREEN
      if (currentConnectedState) {
        _navMode = NavigationMode::FULLSCREEN;
        _needRedraw = true;
        Serial.println("BLE connected - Switching to FULLSCREEN navigation mode");
      } 
      // Jika baru terputus, otomatis mematikan mode navigasi
      else {
        _navMode = NavigationMode::NAV_DISABLED;
        _needRedraw = false; // Tidak perlu menggambar ulang layar navigasi
        Serial.println("BLE disconnected - Navigation mode DISABLED");
        
        // Saat terputus, memastikan layar navigasi tidak ditampilkan
        if (_navScreen && _navScreen->isScreenReady()) {
          // Tidak memanggil display() di sini untuk menghindari menampilkan layar navigasi
          _navScreen->create(); // Membuat ulang screen (akan menyembunyikan komponen)
          _navScreen->setHomeMode(_homeMode);
        }
        
        // Segera keluar dari fungsi update agar tidak lagi memperbarui layar navigasi
        return;
      }
    }
    
    // Jika tidak terhubung atau mode navigasi telah dimatikan, tidak memproses lebih lanjut
    if (_navMode == NavigationMode::NAV_DISABLED || !ChronosManager::getInstance().isConnected()) {
      return;
    }

    // Ikon baru harus tampil segera, tanpa menunggu interval data navigasi.
    const uint32_t iconVersion = ChronosManager::getInstance().getNavIconVersion();
    if (iconVersion != _lastIconVersion) {
      _lastIconVersion = iconVersion;
      if (_navMode == NavigationMode::FULLSCREEN && _navScreen != nullptr &&
          _navScreen->isScreenReady()) {
        AppNavigation navData = ChronosManager::getInstance().getNavData();
        _navData = navData;
        drawFullscreenNavigation(navData);
      }
    }
    
    // Memperbarui waktu
    unsigned long currentTime = millis();
    
    // Jika berada di mode FULLSCREEN, memastikan layar selalu ditampilkan
    static unsigned long lastRefreshTime = 0;
    if (_navMode == NavigationMode::FULLSCREEN && currentTime - lastRefreshTime >= 500) {
      lastRefreshTime = currentTime;
      
      // Memastikan screen selalu ditampilkan setiap 500ms meskipun tidak ada data baru
      if (_navScreen && _navScreen->isScreenReady()) {
        _navScreen->display();
      }
    }
    
    // Memeriksa informasi petunjuk arah baru (hanya setiap 1 detik)
    if (currentTime - _lastUpdateTime >= Config::NAV_UPDATE_INTERVAL) {
      _lastUpdateTime = currentTime;
      
      // Mengambil data navigasi saat ini
      AppNavigation navData = ChronosManager::getInstance().getNavData();
      
      // Memeriksa jika navigasi berubah dari active ke inactive
      bool wasActive = _navData.active && _navData.isNavigation;
      bool isActive = navData.active && navData.isNavigation;

      // Jika berubah dari active -> inactive, perlu mengatur ulang UI
      if (wasActive && !isActive) {
        Serial.println("Navigation changed from active to inactive, updating UI");
        _needRedraw = true;
        // Memperbarui data dan menggambar ulang layar
        if (_navMode == NavigationMode::FULLSCREEN && _navScreen && _navScreen->isScreenReady()) {
          // Memastikan UI diperbarui dengan benar
          _navScreen->updateNavigation(navData);
         
          drawFullscreenNavigation(navData);
        }
      }
      
      if (ChronosManager::getInstance().isNavigating()) {
        // Memeriksa jika ada perubahan dari data sebelumnya
        bool dataChanged = (_navData.active != navData.active) ||
                          (_navData.isNavigation != navData.isNavigation) ||
                          (_navData.title != navData.title) ||
                          (_navData.directions != navData.directions) ||
                          (_navData.distance != navData.distance) ||
                          (_navData.eta != navData.eta) ||
                          (_navData.duration != navData.duration) ||
                          (_navData.hasIcon != navData.hasIcon) ||
                          (_navData.iconCRC != navData.iconCRC);
        
        // Memeriksa jika perlu menampilkan peringatan belokan
        const String alertSource = navData.title.length() > 0
                                       ? navData.title
                                       : navData.distance;
        const float distance = parseDistanceMeters(alertSource);
        const bool validDistance = distance >= 0.0f;
        
        if (validDistance && distance <= Config::NAV_ALERT_DISTANCE && !_alertActive && navData.active) {
          _alertActive = true;
          _alertStartTime = currentTime;
          _needRedraw = true;
          Serial.printf("Navigation alert! Distance: %.1fm, Direction: %s\n", 
                      distance, navData.directions.c_str());
        }
        
        // Memperbarui status peringatan
        if (_alertActive && currentTime - _alertStartTime >= ALERT_DURATION) {
          _alertActive = false;
        }
        
        // Hanya memperbarui layar saat ada perubahan data atau perlu peringatan
        if (dataChanged || _needRedraw) {
          if (_navMode == NavigationMode::FULLSCREEN) {
            drawFullscreenNavigation(navData);
          }
          
          // Menyimpan data terbaru
          _navData = navData;
          _needRedraw = false;
        }
      }
    }
  }
  
  // Beralih antar mode petunjuk arah
  void toggleNavigationMode() {
    if (!ChronosManager::getInstance().isConnected()) {
      _navMode = NavigationMode::NAV_DISABLED;
      return;
    }
    
    switch (_navMode) {
      case NavigationMode::BACKGROUND:
        _navMode = NavigationMode::FULLSCREEN;
        break;
      case NavigationMode::FULLSCREEN:
        _navMode = NavigationMode::BACKGROUND;
        break;
      case NavigationMode::NAV_DISABLED:
        _navMode = NavigationMode::FULLSCREEN;
        break;
    }
    
    _needRedraw = true;
    Serial.printf("Navigation mode toggled to: %d\n", (int)_navMode);
  }
  
  bool isConnected() {
    return ChronosManager::getInstance().isConnected();
  }
  
  bool isNavigating() {
    return ChronosManager::getInstance().isNavigating();
  }
  
  NavigationMode getNavigationMode() {
    return _navMode;
  }

  void setDisplaySuspended(bool suspended) {
    if (!suspended && _homeMode) {
      return;
    }
    if (_displaySuspended == suspended) {
      return;
    }
    _displaySuspended = suspended;

    if (suspended) {
      if (_blankScreen == nullptr) {
        _blankScreen = lv_obj_create(NULL);
        if (_blankScreen != nullptr) {
          lv_obj_set_style_bg_color(_blankScreen, lv_color_black(), LV_PART_MAIN);
          lv_obj_set_style_bg_opa(_blankScreen, 255, LV_PART_MAIN);
          lv_obj_clear_flag(_blankScreen, LV_OBJ_FLAG_SCROLLABLE);
        }
      }
      if (_blankScreen != nullptr) {
        lv_scr_load(_blankScreen);
      }
      Serial.println("Navigation display suspended - idle animation active");
    } else {
      _needRedraw = true;
      if (ChronosManager::getInstance().isConnected() &&
          _navMode == NavigationMode::NAV_DISABLED) {
        _navMode = NavigationMode::FULLSCREEN;
      }
      if (_navScreen != nullptr && _navScreen->isScreenReady()) {
        _navScreen->setHomeMode(_homeMode);
        _navScreen->display();
      }
      Serial.println("Navigation display resumed");
    }
  }

  bool isDisplaySuspended() {
    return _displaySuspended;
  }

  // Pilih apakah layar fullscreen dipakai sebagai HOME (jam besar) atau
  // NAVIGATION (kartu). Di-set oleh state machine (main.cpp).
  void setHomeMode(bool home) {
    _homeMode = home;
    if (_navScreen != nullptr && _navScreen->isScreenReady()) {
      _navScreen->setHomeMode(home);
    }
  }

  bool isHomeMode() {
    return _homeMode;
  }
  
  // Mengambil data navigasi saat ini
  AppNavigation getNavData() {
    return ChronosManager::getInstance().getNavData();
  }
  
  // Memperbarui data navigasi
  void updateNavData(const AppNavigation& navData) {
    // Memeriksa jika navigasi berubah dari active ke inactive
    bool wasActive = _navData.active && _navData.isNavigation;
    bool isActive = navData.active && navData.isNavigation;
    
    // Jika status active berubah atau data sedang active, perlu menggambar ulang
    if (wasActive != isActive || isActive) {
      _navData = navData;
      _needRedraw = true;
      
      // Mencatat log saat status navigasi berubah
      if (wasActive && !isActive) {
        Serial.println("Navigation changed from active to inactive (updateNavData)");
      } else if (!wasActive && isActive) {
        Serial.println("Navigation changed from inactive to active (updateNavData)");
      }
      
      // Menggambar ulang layar segera jika berada di mode FULLSCREEN
      if (_navMode == NavigationMode::FULLSCREEN && _navScreen && _navScreen->isScreenReady()) {
        drawFullscreenNavigation(navData);
      }
    }
  }
  
  // Menampilkan navigasi layar penuh menggunakan NavigationScreenLVGL
  void drawFullscreenNavigation(const AppNavigation& navData) {
    if (_homeMode) {
      return;
    }
    if (_displaySuspended) {
      return;
    }

    if (!_navScreen) {
      Serial.println("Cannot display navigation: _navScreen is null");
      return;
    }

    // Sinkronkan mode HOME/NAVIGATION sebelum render.
    _navScreen->setHomeMode(_homeMode);
    
    // Memperbarui data navigasi untuk NavigationScreen
    _navScreen->updateNavigation(navData);
    
    // Menentukan status active navigasi
    bool isActive = navData.active && navData.isNavigation;
    
    // Memverifikasi screen sudah dibuat
    if (_navScreen->isScreenReady()) {
      // Hanya menampilkan saat terhubung dan tidak dalam mode NAV_DISABLED
      if (ChronosManager::getInstance().isConnected() && _navMode != NavigationMode::NAV_DISABLED) {
        _navScreen->display();
        
        _navScreen->updateUIBasedOnNavigationState();
        
        // Memastikan LVGL diperbarui segera
        LVGL_Display::getInstance().update();
      }
    } else {
      Serial.println("ERROR: Navigation screen not ready, recreating...");
      // Mencoba membuat ulang screen
      _navScreen->create();
      if (_navScreen->isScreenReady()) {
        // Hanya menampilkan saat terhubung dan tidak dalam mode NAV_DISABLED
        if (ChronosManager::getInstance().isConnected() && _navMode != NavigationMode::NAV_DISABLED) {
          _navScreen->display();
          LVGL_Display::getInstance().update();
        }
      }
    }
    
    // Menyimpan data terbaru
    _navData = navData;
  }
  
  static NavigationManagerLVGL& getInstance() {
    static NavigationManagerLVGL instance;
    return instance;
  }
};

#endif // NAVIGATION_MANAGER_LVGL_H
