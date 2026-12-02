#ifndef BLE_STATUS_OVERLAY_H
#define BLE_STATUS_OVERLAY_H

#include <Arduino.h>
#include "LGFX_Config.h" // Menggunakan definisi LGFX terpusat
// Kelas untuk menampilkan status koneksi BLE
class BLEStatusOverlay {
private:
  LGFX* _tft = nullptr;
  bool _isShowing = false;
  unsigned long _showStartTime = 0;
  static constexpr unsigned long SHOW_DURATION = 2000; // 2 detik
  
public:
  BLEStatusOverlay() {}
  
  void init(LGFX* tft) {
    _tft = tft;
  }
  
  // Menampilkan notifikasi koneksi BLE
  void showConnected() {
    if (!_tft) return;
    
    // Menampilkan overlay notifikasi di sudut kanan atas
    int x = _tft->width() - 100;
    int y = 5;
    int width = 95;
    int height = 30;
    
    _tft->fillRoundRect(x, y, width, height, 5, TFT_DARKGREEN);
    _tft->drawRoundRect(x, y, width, height, 5, TFT_GREEN);
    
    _tft->setTextColor(TFT_WHITE);
    _tft->setTextSize(1);
    _tft->setCursor(x + 10, y + 10);
    _tft->println("BLE TERHUBUNG");
    
    _isShowing = true;
    _showStartTime = millis();
  }
  
  // Menampilkan notifikasi putus koneksi BLE
  void showDisconnected() {
    if (!_tft) return;
    
    // Menampilkan overlay notifikasi di sudut kanan atas
    int x = _tft->width() - 100;
    int y = 5;
    int width = 95;
    int height = 30;
    
    _tft->fillRoundRect(x, y, width, height, 5, TFT_MAROON);
    _tft->drawRoundRect(x, y, width, height, 5, TFT_RED);
    
    _tft->setTextColor(TFT_WHITE);
    _tft->setTextSize(1);
    _tft->setCursor(x + 10, y + 10);
    _tft->println("BLE TERPUTUS");
    
    _isShowing = true;
    _showStartTime = millis();
  }
  
  // Memperbarui dan memeriksa apakah notifikasi perlu dimatikan
  void update() {
    if (_isShowing && millis() - _showStartTime >= SHOW_DURATION) {
      _isShowing = false;
      // Tidak perlu menghapus notifikasi karena layar akan diperbarui oleh video atau navigasi
    }
  }
  
  bool isShowing() {
    return _isShowing;
  }
  
  static BLEStatusOverlay& getInstance() {
    static BLEStatusOverlay instance;
    return instance;
  }
};

#endif // BLE_STATUS_OVERLAY_H
