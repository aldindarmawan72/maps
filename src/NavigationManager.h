#ifndef NAVIGATION_MANAGER_H
#define NAVIGATION_MANAGER_H

#include <Arduino.h>
#include "Config.h"
#include "LGFX_Config.h"  // Pastikan LGFX sudah didefinisikan sebelumnya
#include "NavIconRenderer.h" // Menambahkan header untuk NavIconRenderer
#include "BLEStatusOverlay.h"
#include "ChronosTypes.h"
#include "ChronosManager.h" // Dipindahkan ke bawah setelah LGFX_Config.h
#include "NavigationScreen.h" // Menambahkan header untuk NavigationScreen baru

// ===== NAVIGATION MODE =====
enum class NavigationMode {
  NAV_DISABLED,   // Nonaktifkan navigasi
  BACKGROUND,     // Berjalan di latar (menampilkan notifikasi kecil saat ada belokan)
  FULLSCREEN      // Mode navigasi layar penuh
};

// ===== PENGELOLA NAVIGASI =====
class NavigationManager {
private:
  NavigationMode _navMode = NavigationMode::NAV_DISABLED;
  unsigned long _lastUpdateTime = 0;
  bool _needRedraw = false;
  bool _alertActive = false;
  unsigned long _alertStartTime = 0;
  static constexpr unsigned long ALERT_DURATION = 3000; // 3 detik
  LGFX* _tft = nullptr;
  
  // Data navigasi tersimpan untuk membandingkan perubahan
  AppNavigation _lastNavData;
  
  // Menambahkan instance NavigationScreen
  NavigationScreen* _navScreen = nullptr;
  
public:
  // Memungkinkan akses Chronos dari luar (untuk memulai ulang iklan)
  ChronosManager& getChronos() { return ChronosManager::getInstance(); }
  
public:
  NavigationManager() {
    // Initialize lastNavData with default values
    _lastNavData.active = false;
    _lastNavData.eta = "Navigation";
    _lastNavData.title = "Chronos";
    _lastNavData.duration = "Inactive";
    _lastNavData.distance = "";
    _lastNavData.speed = "";
    _lastNavData.directions = "Start navigation on Google maps";
    _lastNavData.hasIcon = false;
    _lastNavData.isNavigation = false;
    _lastNavData.iconCRC = 0xFFFFFFFF;
  }
  
  void init(LGFX* tft) {
    _tft = tft;
    
    // Menginisialisasi NavigationScreen
    _navScreen = new NavigationScreen(*tft);
    
    // Menginisialisasi Chronos Manager
    if (Config::NAVIGATION_ENABLED) {
      ChronosManager::getInstance().init(tft);
      
      // Memperbarui objek Chronos untuk NavigationScreen
      _navScreen->setChronos(&ChronosManager::getInstance().getChronos());
      
      Serial.println("Navigation Manager initialized");
      
      // Memulai dalam mode latar belakang
      _navMode = NavigationMode::BACKGROUND;
    }
  }
  
  void update() {
    // Memperbarui Chronos Manager
    ChronosManager::getInstance().update();
    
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
        BLEStatusOverlay::getInstance().showConnected();
      } 
      // Jika baru terputus, otomatis menonaktifkan mode navigasi
      else {
        _navMode = NavigationMode::NAV_DISABLED;
        Serial.println("BLE disconnected - Navigation mode DISABLED");
        BLEStatusOverlay::getInstance().showDisconnected();
      }
    }
    
    // Jika tidak terhubung atau mode navigasi nonaktif, tidak memproses lebih lanjut
    if (_navMode == NavigationMode::NAV_DISABLED || !ChronosManager::getInstance().isConnected()) {
      return;
    }
    
    unsigned long currentTime = millis();
    
    // Memeriksa info navigasi baru
    if (currentTime - _lastUpdateTime >= Config::NAV_UPDATE_INTERVAL) {
      _lastUpdateTime = currentTime;
      
      if (ChronosManager::getInstance().isNavigating()) {
        AppNavigation navData = ChronosManager::getInstance().getNavData();
        
        // Memeriksa apakah ada perubahan dari data sebelumnya
        bool dataChanged = (_lastNavData.active != navData.active) || 
                          (_lastNavData.title != navData.title) ||
                          (_lastNavData.directions != navData.directions) ||
                          (_lastNavData.distance != navData.distance);
        
        // Memeriksa apakah perlu menampilkan peringatan belokan
        float distance = navData.distance.toFloat();
        if (distance <= Config::NAV_ALERT_DISTANCE && !_alertActive && navData.active) {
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
        
        // Memperbarui layar jika ada perubahan atau peringatan
        if (dataChanged || _needRedraw) {
          if (_navMode == NavigationMode::FULLSCREEN) {
            drawFullscreenNavigation(navData);
          }
          
          // Menyimpan data terbaru
          _lastNavData = navData;
          _needRedraw = false;
        }
      }
    }
  }
  
  // Beralih antara mode-mode navigasi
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
  
  // Mengambil data navigasi saat ini
  AppNavigation getNavData() {
    return ChronosManager::getInstance().getNavData();
  }
  
  // Menampilkan navigasi layar penuh menggunakan NavigationScreen
  void drawFullscreenNavigation(const AppNavigation& navData) {
    if (!_tft || !_navScreen) return;
    
    // Mengonversi dari AppNavigation ke Navigation untuk digunakan dengan NavigationScreen
    const Navigation& chronosNav = ChronosManager::getInstance().getChronos().getNavigation();
    
    // Memperbarui objek Chronos untuk NavigationScreen
    _navScreen->setChronos(&ChronosManager::getInstance().getChronos());
    
    // Memperbarui data navigasi untuk NavigationScreen
    _navScreen->updateNavigation(chronosNav);
    
    // Menampilkan layar navigasi baru sesuai desain smartwatch Android
    _navScreen->display();
    
    // Mencetak info debug
    Serial.println("Displaying new navigation screen (Android style)");
    Serial.println("Title: [" + chronosNav.title + "]");
    Serial.println("Directions: [" + chronosNav.directions + "]");
    Serial.println("Distance: [" + chronosNav.distance + "]");
    Serial.println("Duration: [" + chronosNav.duration + "]");
    Serial.println("ETA: [" + chronosNav.eta + "]");
    
    char timeStr[10];
    sprintf(timeStr, "%02d:%02d", 
            ChronosManager::getInstance().getChronos().getHour(), 
            ChronosManager::getInstance().getChronos().getMinute());
    Serial.printf("Current Time: %s\n", timeStr);
  }
  
  static NavigationManager& getInstance() {
    static NavigationManager instance;
    return instance;
  }
};

#endif // NAVIGATION_MANAGER_H
