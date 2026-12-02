#ifndef CHRONOS_TYPES_H
#define CHRONOS_TYPES_H

#include <Arduino.h>

// Struktur data navigasi
struct AppNavigation {
    bool active = false;
    bool hasIcon = false;
    bool isNavigation = false;
    uint32_t iconCRC = 0;
    String eta = "";         // Waktu tiba di tujuan
    String title = "";       // Nama jalan/tempat saat ini
    String duration = "";    // Waktu tersisa perjalanan
    String distance = "";    // Jarak ke tujuan
    String speed = "";       // Kecepatan saat ini
    String directions = "";  // Petunjuk belok berikutnya
    uint8_t icon[384];       // 96*4 bytes for icon data
    
    // Constructor default
    AppNavigation() {
        active = false;
        hasIcon = false;
        isNavigation = false;
        iconCRC = 0xFFFFFFFF;
        eta = "Navigation";
        title = "Buka Google Maps di HP";
        duration = "";
        distance = "";
        speed = "";
        directions = "Start navigation on Google maps";
        memset(icon, 0, sizeof(icon));
    }
};

// Enums for configuration types
enum class AppConfigType {
    CF_TIME,
    CF_NAV_DATA,
    CF_NAV_ICON,
    CF_PBAT,
    CF_ALARM,
    CF_USER,
    CF_SED,
    CF_QUIET,
    CF_RTW,
    CF_HOURLY,
    CF_CAMERA,
    CF_LANG,
    CF_HR24,
    CF_SLEEP,
    CF_APP,
    CF_CONTACT,
    CF_QR,
    CF_FONT,
    CF_RST,
    CF_SYNCED,
    CF_MUSIC
};

#endif // CHRONOS_TYPES_H
