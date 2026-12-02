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

// WhatsApp notification overlay
namespace ConfigWhatsApp {
  constexpr unsigned long SHOW_DURATION_MS = 4000; // popup tampil 4 detik
  // Icon ID WhatsApp dari aplikasi Chronos. Bila tidak yakin, deteksi juga
  // lewat kata kunci teks (lihat isWhatsAppNotification).
  constexpr int ICON_ID_WHATSAPP = 20;
  // DEBUG: tampilkan overlay untuk SEMUA notifikasi (untuk verifikasi tampilan
  // dan melihat icon ID tiap app di Serial). Set false setelah dikonfigurasi.
  constexpr bool SHOW_ALL = false;
  // DEBUG: tampilkan popup contoh saat boot untuk menguji jalur render.
  constexpr bool SELF_TEST = false;
}

#endif // CONFIG_H
