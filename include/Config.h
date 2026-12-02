#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

// Shared configuration settings used by multiple files
namespace Config {
  // Navigation settings
  constexpr bool NAVIGATION_ENABLED = true;
  constexpr uint16_t NAV_UPDATE_INTERVAL = 2000; // ms - Menaikkan waktu menjadi 2 detik untuk mengurangi frekuensi pembaruan
  constexpr uint16_t NAV_ALERT_DISTANCE = 100;   // m
  
  // LVGL update interval
  constexpr uint16_t LVGL_UPDATE_INTERVAL = 20;  // ms

  // Idle-video <-> home cycle (only while music is playing and no navigation)
  constexpr unsigned long HOME_DISPLAY_MS = 15000; // 15 s HOME display per cycle
}

// WhatsApp notification overlay
namespace ConfigWhatsApp {
  constexpr unsigned long SHOW_DURATION_MS = 4000; // popup tampil 4 detik
  // Icon ID WhatsApp dari aplikasi Chronos (lihat icon font NotoEmoji/Chronos).
  // Bila tidak yakin, deteksi juga lewat kata kunci teks di bawah.
  constexpr int ICON_ID_WHATSAPP = 20;
  // DEBUG: tampilkan overlay untuk SEMUA notifikasi (verifikasi tampilan +
  // lihat icon ID tiap app di Serial). Set false setelah dikonfigurasi.
  constexpr bool SHOW_ALL = false;
  // DEBUG: tampilkan popup contoh saat boot untuk menguji jalur render.
  constexpr bool SELF_TEST = false;
}

#endif // CONFIG_H
