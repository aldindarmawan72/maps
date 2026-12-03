#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

// Aktifkan log debug musik (rx/snap/render). Matikan saat produksi.
#define MUSIC_DEBUG 0
// Aktifkan dump hex mentah "Received data: ..." tiap paket (bising).
#define BLE_RAW_DUMP 0

// Shared configuration settings used by multiple files
namespace Config {
  // Navigation settings
  constexpr bool NAVIGATION_ENABLED = true;  // Aktifkan/nonaktifkan fitur navigasi
  constexpr uint16_t NAV_UPDATE_INTERVAL = 1000; // Interval pembaruan info navigasi (ms)
  constexpr uint16_t NAV_ALERT_DISTANCE = 100;   // Jarak peringatan belok (meter)

  // Idle-video <-> home cycle (only while music is playing and no navigation)
  constexpr unsigned long HOME_DISPLAY_MS = 15000; // 15 s HOME display per cycle
}

// Home screen
namespace ConfigHome {
  constexpr long GMT_OFFSET = 7 * 3600;
  constexpr const char* BACKEND_URL = "http://192.168.1.10:3000/health";
  constexpr unsigned long BACKEND_PING_MS = 15000;
  constexpr uint32_t BACKEND_TIMEOUT_MS = 2000;
}

#if __has_include("Secrets.h")
#include "Secrets.h"
#endif
#ifndef SECRET_WIFI_SSID
#define SECRET_WIFI_SSID "YOUR_WIFI"
#endif
#ifndef SECRET_WIFI_PASSWORD
#define SECRET_WIFI_PASSWORD "YOUR_PASSWORD"
#endif

// WiFi web control
namespace ConfigWeb {
  constexpr bool ENABLED = true;
  constexpr const char* AP_SSID = "ArviWatch";
  constexpr const char* AP_PASSWORD = "12345678";
  constexpr const char* STA_SSID = SECRET_WIFI_SSID;
  constexpr const char* STA_PASSWORD = SECRET_WIFI_PASSWORD;
  constexpr unsigned long STA_CONNECT_TIMEOUT_MS = 30000;
}

// WhatsApp notification overlay
namespace ConfigWhatsApp {
  constexpr unsigned long SHOW_DURATION_MS = 4000; // popup tampil 4 detik
  // Icon ID aplikasi Chronos: 0x0A = WhatsApp, 0x20 = WhatsApp Business.
  constexpr int ICON_ID_WHATSAPP = 10;
  constexpr int ICON_ID_WHATSAPP_BUSINESS = 32;
  // DEBUG: tampilkan overlay untuk SEMUA notifikasi (untuk verifikasi tampilan
  // dan melihat icon ID tiap app di Serial). Set false setelah dikonfigurasi.
  constexpr bool SHOW_ALL = false;
  // DEBUG: tampilkan popup contoh saat boot untuk menguji jalur render.
  constexpr bool SELF_TEST = false;
}

#endif // CONFIG_H
