#ifndef CHRONOS_MANAGER_H
#define CHRONOS_MANAGER_H

#include <Arduino.h>
#include "Config.h"
// Include our types first
#include "ChronosTypes.h"
// Then include ChronosESP32 adapter
#include "ChronosESP32Adapter.h"
#include "WhatsAppOverlay.h"

// Forward declarations
class LGFX;
class Navigation;

// Kelas pengelola interaksi dengan aplikasi Chronos menggunakan library ChronosESP32
class ChronosManager {
private:
    ChronosESP32Adapter* chronos = nullptr;
    LGFX* _tft = nullptr;
    bool _isConnected = false;
    bool _isNavigating = false;
    String _address;
    
    // Data navigasi saat ini
    AppNavigation _navData;
    volatile uint32_t _navIconVersion = 0;

    unsigned long _speedSampleMs = 0;
    float _speedLastDistanceM = -1.0f;
    float _speedEstKmh = 0.0f;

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

    void updateEstimatedSpeed(const String& distance, const String& appSpeed) {
        if (appSpeed.length() > 0) {
            _speedLastDistanceM = -1.0f;
            _speedEstKmh = 0.0f;
            return;
        }

        const float meters = parseDistanceMeters(distance);
        if (meters < 0.0f) {
            _speedLastDistanceM = -1.0f;
            return;
        }

        const unsigned long now = millis();
        if (_speedLastDistanceM < 0.0f || _speedSampleMs == 0) {
            _speedLastDistanceM = meters;
            _speedSampleMs = now;
            return;
        }

        const unsigned long dtMs = now - _speedSampleMs;
        if (dtMs < 300) {
            return;
        }

        float delta = _speedLastDistanceM - meters;
        if (delta < 0.0f) {
            delta = 0.0f;
        }
        const float instKmh = (delta / (dtMs / 1000.0f)) * 3.6f;
        const float alpha = (instKmh < _speedEstKmh) ? 0.5f : 0.3f;
        _speedEstKmh += alpha * (instKmh - _speedEstKmh);
        if (_speedEstKmh < 0.5f) {
            _speedEstKmh = 0.0f;
        }

        char buf[16];
        snprintf(buf, sizeof(buf), "%.0f km/j", _speedEstKmh);
        _navData.speed = buf;

        _speedLastDistanceM = meters;
        _speedSampleMs = now;
    }

    // Snapshot info lagu, hanya diperbarui di loop utama saat versi berubah
    MusicInfo _musicSnapshot;
    uint32_t _musicVersion = 0;
    // Set by the BLE callback task; consumed (snapshot + clear) by update().
    volatile bool _musicDirty = false;
    volatile uint8_t _musicState = 0;
    portMUX_TYPE _musicMux = portMUX_INITIALIZER_UNLOCKED;
    
    // Callback saat menerima ikon navigasi
    static void iconCallbackHandler(uint8_t icon, String data) {
        ChronosManager& instance = getInstance();
        
        Serial.println("Received navigation icon: " + String(icon));
        instance._navData.hasIcon = true;
        instance.handleConfigChange(ConfigType::CF_NAV_ICON, icon, 0);
    }
    
    // Callback saat status koneksi berubah
    static void connectCallbackHandler(bool connected) {
        ChronosManager& instance = getInstance();
        instance._isConnected = connected;
        
        Serial.println(connected ? "BLE connected to Chronos app" : "BLE disconnected from Chronos app");
        
        // Memanggil fungsi penangan perubahan koneksi
        instance.handleConnectionChange(connected);
    }
    
    // Callback saat menerima info config - desainnya identik dengan contoh
    static void configCallbackHandler(ConfigType config, uint32_t value1, uint32_t value2) {
        ChronosManager& instance = getInstance();
        
        switch (config)
        {
        case ConfigType::CF_NAV_DATA:
            Serial.print("Navigation state: ");
            Serial.println(value1 ? "Active" : "Inactive");
            
            // Menandai bahwa status navigation telah berubah
            instance._isNavigating = value1 == 1;
            instance._navData.active = value1 == 1;

            if (!value1) {
                instance._speedLastDistanceM = -1.0f;
                instance._speedEstKmh = 0.0f;
            }
            
            // Jika navigation sedang aktif, ambil data navigation
            if (value1) {
                if (instance.chronos != nullptr) {
                    // Mengambil info navigation dari objek ChronosESP32
                    Navigation nav = instance.chronos->getNavigation();
                    
                    // Memperbarui data navigation sesuai urutan baru
                    instance._navData.distance = nav.distance;
                    instance._navData.duration = nav.duration;
                    instance._navData.eta = nav.eta;
                    instance._navData.directions = nav.directions;
                    instance._navData.title = nav.title;
                    instance._navData.speed = nav.speed;
                    instance.updateEstimatedSpeed(nav.distance, nav.speed);
                    instance._navData.hasIcon = nav.hasIcon;
                    instance._navData.isNavigation = nav.isNavigation;
                    
                    // Menyalin data ikon jika ada
                    if (nav.hasIcon) {
                        memcpy(instance._navData.icon, nav.icon, ICON_DATA_SIZE);
                        instance._navData.iconCRC = nav.iconCRC;
                    }
                    
                    // Mencetak info debug sesuai urutan baru
                    Serial.println(nav.distance);
                    Serial.println(nav.duration);
                    Serial.println(nav.eta);
                    Serial.println(nav.directions);
                    Serial.println(nav.title);
                    Serial.println(nav.speed);
                }
            }
            break;
            
        case ConfigType::CF_NAV_ICON:
            Serial.print("CF_NAV_ICON Navigation Icon data, position: ");
            Serial.println(value1);
            Serial.print("Icon CRC: ");
            Serial.printf("0x%08X\n", value2);
            
            // Menangani saat menerima data ikon
            if (instance.chronos != nullptr) {
                Navigation nav = instance.chronos->getNavigation();
                instance._navData.hasIcon = nav.hasIcon;
                instance._navData.iconCRC = nav.iconCRC;
                
                // Menyalin data ikon dari Navigation ke AppNavigation
                if (nav.hasIcon) {
                    // Menyalin seluruh data ikon
                    memcpy(instance._navData.icon, nav.icon, ICON_DATA_SIZE);
                    instance._navIconVersion++;
                }
            }
            break;
            
        case ConfigType::CF_TIME:
            Serial.println("Received time sync from app");
            break;
            
        case ConfigType::CF_MUSIC: {
            // This runs in the NimBLE callback task. Do NOT copy the library's
            // String members here (concurrent String alloc/free across cores
            // corrupts the heap and leaves the snapshot empty). Just take the
            // scalar state + bump a dirty flag; the main loop snapshots under a
            // critical section in update().
            instance._musicState = value2;
            instance._musicDirty = true;
            break;
        }
            
        default:
            Serial.printf("Received config type: %d, values: %u, %u\n", 
                         (int)config, value1, value2);
            break;
        }
    }
    
    // Mendeteksi apakah notifikasi berasal dari WhatsApp.
    // Prioritas: icon ID dari aplikasi Chronos. Bila aplikasi mengirim ikon generik,
    // fallback ke pencocokan kata kunci (nama aplikasi WhatsApp / pengirim WhatsApp)
    // pada field app/title/message.
    static bool isWhatsAppNotification(const Notification& n) {
        if (n.icon == ConfigWhatsApp::ICON_ID_WHATSAPP ||
            n.icon == ConfigWhatsApp::ICON_ID_WHATSAPP_BUSINESS) {
            return true;
        }
        if (n.app.equalsIgnoreCase("whatsapp") ||
            n.app.equalsIgnoreCase("whatsapp business")) {
            return true;
        }
        // Fallback teks: beberapa ROM menyertakan label "WhatsApp" pada notifikasi.
        if (n.title.indexOf("WhatsApp") >= 0 || n.message.indexOf("WhatsApp") >= 0) {
            return true;
        }
        return false;
    }

    // Callback saat menerima notifikasi
    // CATATAN: berjalan di task NimBLE. Jangan sentuh LVGL di sini; cukup push ke
    // antrean WhatsAppOverlay yang thread-safe.
    static void notificationCallbackHandler(Notification notification) {
        Serial.print("Notification received at ");
        Serial.println(notification.time);
        Serial.print("From: ");
        Serial.print(notification.app);
        Serial.print("\tIcon: ");
        Serial.println(notification.icon);
        Serial.println(notification.title);
        Serial.println(notification.message);

        bool wa = isWhatsAppNotification(notification);
        Serial.printf("[NOTIF] icon=%d app='%s' isWhatsApp=%d\n",
                      notification.icon, notification.app.c_str(), wa ? 1 : 0);

        if (wa || ConfigWhatsApp::SHOW_ALL) {
            Serial.println("[WA] notification queued");
            WhatsAppOverlay::getInstance().enqueue(notification);
        }
    }
    
    // Callback saat menerima info waktu
    static void timeCallbackHandler(uint8_t hour, uint8_t minute, uint8_t second, uint8_t day, uint8_t month, uint16_t year) {
        ChronosManager& instance = getInstance();
        
        Serial.printf("Received time: %02d:%02d:%02d %02d/%02d/%04d\n", 
                     hour, minute, second, day, month, year);
        
        instance.handleConfigChange(ConfigType::CF_TIME, 0, 0);
    }

public:
    // Mengambil objek Chronos asli
    ChronosESP32Patched& getChronos() {
        return chronos->getChronos();
    }
    ChronosManager() {
        // Initialize navigation data with default values
        _navData.active = false;
        _navData.eta = "Navigation";
        _navData.title = "MrVocSi";
        _navData.duration = "";
        _navData.distance = "";
        _navData.speed = "";
        _navData.directions = "";
        _navData.hasIcon = false;
        _navData.isNavigation = false;
        _navData.iconCRC = 0xFFFFFFFF;
        
        // Membuat objek adapter untuk ChronosESP32
        chronos = new ChronosESP32Adapter();
    }
    
    ~ChronosManager() {
        if (chronos != nullptr) {
            delete chronos;
            chronos = nullptr;
        }
    }
    
    void init(LGFX* tft) {
        _tft = tft;
        
        Serial.println("Initializing Chronos Manager with ChronosESP32 library...");
        
        // Mendaftarkan semua callback sebelum inisialisasi, seperti pada contoh
        if (chronos != nullptr) {
            // Mendaftarkan callback yang identik dengan file contoh
            chronos->setConnectionCallback(connectCallbackHandler);
            chronos->setNotificationCallback(notificationCallbackHandler);
            chronos->setConfigurationCallback(configCallbackHandler);
            
            Serial.println("All callbacks registered successfully");
        }
        
        // Menginisialisasi BLE dengan nama perangkat yang tepat "Chronos"
        if (chronos->begin(false)) {
            Serial.println("ChronosESP32 initialized successfully");
            
            // Menyimpan alamat BLE
            _address = NimBLEDevice::getAddress().toString().c_str();
            
            // Mengatur level baterai
            chronos->setBattery(100, false);
            
            Serial.println("Chronos Manager initialized");
            Serial.println("BLE address: " + _address);
        } else {
            Serial.println("Failed to initialize ChronosESP32");
        }
    }
    
    void update() {
        // Memanggil loop() ChronosESP32 untuk menangani tugas internal, seperti pada contoh
        if (chronos != nullptr) {
            chronos->loop();

            // Hanya menyalin data musik saat callback BLE telah memberi tahu ada versi baru.
            // Pembacaan String dari library terjadi di loop utama (bukan task
            // NimBLE). Lock singkat untuk menghindari snapshot saat packet sedang di-parse.
            if (_musicDirty) {
                portENTER_CRITICAL(&_musicMux);
                _musicDirty = false;
                MusicInfo copy = chronos->getMusicInfo();
                _musicSnapshot = copy;
                _musicState = copy.state;
                portEXIT_CRITICAL(&_musicMux);
#if MUSIC_DEBUG
                Serial.printf("[MUSIC] snap title='%s' artist='%s' state=%d\n",
                              _musicSnapshot.title.c_str(),
                              _musicSnapshot.artist.c_str(),
                              (int)_musicSnapshot.state);
#endif
            }
        }
        
        // Memeriksa status koneksi BLE
        bool currentConnected = isConnected();
        static bool lastConnected = false;
        
        // Menangani perubahan status koneksi
        if (currentConnected != lastConnected) {
            if (currentConnected) {
                // Baru terhubung
                handleConnectionChange(true);
                Serial.println("ChronosManager: BLE connected");
            } else {
                // Baru terputus
                handleConnectionChange(false);
                Serial.println("ChronosManager: BLE disconnected");
            }
            lastConnected = currentConnected;
        }
        
        // Mencetak info navigasi saat ini ke Serial setiap 10 detik
        static unsigned long lastNavLog = 0;
        if (_isNavigating && millis() - lastNavLog > 10000) {
            lastNavLog = millis();
            Serial.println("Navigation state: " + String(_isNavigating ? "ACTIVE" : "INACTIVE"));
            
            if (_isNavigating) {
                Serial.println("\n===== CURRENT NAVIGATION DATA =====");
                Serial.println("- Active: " + String(_navData.active ? "true" : "false"));
                Serial.println("- HasIcon: " + String(_navData.hasIcon ? "true" : "false"));
                Serial.println("- IconCRC: 0x" + String(_navData.iconCRC, HEX));
                Serial.println("- Title: " + _navData.title);
                Serial.println("- Distance: " + _navData.distance);
                Serial.println("- Duration: " + _navData.duration);
                Serial.println("- ETA: " + _navData.eta);
                Serial.println("- Directions: " + _navData.directions);
                Serial.println("=================================");
            }
        }
    }
    
    bool isConnected() {
        if (chronos != nullptr) {
            return chronos->isConnected();
        }
        return _isConnected;
    }
    
    bool isNavigating() {
        return _isNavigating;
    }
    
    AppNavigation getNavData() {
        return _navData;
    }

    uint32_t getNavIconVersion() {
        return _navIconVersion;
    }
    
    // Info lagu yang sedang diputar dari HP (YouTube Music, Spotify, ...)
    MusicInfo getMusicInfo() {
        if (chronos != nullptr && chronos->isConnected()) {
            return _musicSnapshot;
        }
        return MusicInfo();
    }
    
    bool isMusicPlaying() {
        return getMusicInfo().state == 1;
    }

    // Musik dianggap aktif (untuk siklus video<->HOME) hanya bila ada judul
    // dan tidak sedang pause.
    bool hasActiveMusic() {
        MusicInfo music = getMusicInfo();
        return music.state == 1 && music.title.length() > 0;
    }
    
    // Mengirim perintah kustom ke perangkat Chronos
    void sendCommand(uint8_t* command, size_t length) {
        if (chronos != nullptr) {
            Serial.println("Sending custom command to Chronos device");
            for (size_t i = 0; i < length; i++) {
                Serial.printf("0x%02X ", command[i]);
            }
            Serial.println();
            
            // Menggunakan adapter untuk mengirim perintah
            chronos->sendCommand(command, length);
        } else {
            Serial.println("Failed to send command: Chronos adapter not initialized");
        }
    }
    
    // Menangani saat status koneksi berubah
    void handleConnectionChange(bool connected) {
        if (connected) {
            Serial.println("BLE connected to Chronos app");
        } else {
            Serial.println("BLE disconnected from Chronos app");
            _isNavigating = false;
            _navData.active = false;
            _speedLastDistanceM = -1.0f;
            _speedEstKmh = 0.0f;
            _musicSnapshot = MusicInfo();
        }
    }
    
    // Mengonversi dari ConfigType ke AppConfigType untuk digunakan secara internal
    AppConfigType convertConfigType(ConfigType config) {
        switch(config) {
            case ConfigType::CF_TIME:
                return AppConfigType::CF_TIME;
            case ConfigType::CF_NAV_DATA:
                return AppConfigType::CF_NAV_DATA;
            case ConfigType::CF_NAV_ICON:
                return AppConfigType::CF_NAV_ICON;
            case ConfigType::CF_PBAT:
                return AppConfigType::CF_PBAT;
            case ConfigType::CF_ALARM:
                return AppConfigType::CF_ALARM;
            case ConfigType::CF_USER:
                return AppConfigType::CF_USER;
            case ConfigType::CF_SED:
                return AppConfigType::CF_SED;
            case ConfigType::CF_QUIET:
                return AppConfigType::CF_QUIET;
            case ConfigType::CF_RTW:
                return AppConfigType::CF_RTW;
            case ConfigType::CF_HOURLY:
                return AppConfigType::CF_HOURLY;
            case ConfigType::CF_CAMERA:
                return AppConfigType::CF_CAMERA;
            case ConfigType::CF_LANG:
                return AppConfigType::CF_LANG;
            case ConfigType::CF_HR24:
                return AppConfigType::CF_HR24;
            case ConfigType::CF_SLEEP:
                return AppConfigType::CF_SLEEP;
            case ConfigType::CF_APP:
                return AppConfigType::CF_APP;
            case ConfigType::CF_CONTACT:
                return AppConfigType::CF_CONTACT;
            case ConfigType::CF_QR:
                return AppConfigType::CF_QR;
            case ConfigType::CF_FONT:
                return AppConfigType::CF_FONT;
            case ConfigType::CF_RST:
                return AppConfigType::CF_RST;
            case ConfigType::CF_SYNCED:
                return AppConfigType::CF_SYNCED;
            case ConfigType::CF_MUSIC:
                return AppConfigType::CF_MUSIC;
            default:
                // Kasus default, mengembalikan CF_TIME
                return AppConfigType::CF_TIME;
        }
    }
    
    // Menangani saat menerima konfigurasi dari aplikasi
    void handleConfigChange(ConfigType config, uint32_t value1, uint32_t value2) {
        // Mengonversi ke AppConfigType
        AppConfigType appConfig = convertConfigType(config);
        
        switch(appConfig) {
            case AppConfigType::CF_TIME:
                Serial.println("Received time sync from app");
                break;
                
            case AppConfigType::CF_NAV_DATA:
                _isNavigating = value1 == 1;
                Serial.printf("Navigation status changed: %s\n", _isNavigating ? "Active" : "Inactive");
                break;
                
            case AppConfigType::CF_NAV_ICON:
                Serial.printf("Received navigation icon: %d\n", (int)value1);
                break;
                
            case AppConfigType::CF_MUSIC:
                break;
                
            default:
                break;
        }
    }
    
    // Memulai ulang iklan BLE untuk memulihkan koneksi
    void restartAdvertising() {
        if (chronos != nullptr) {
            Serial.println("Restarting BLE advertising");
            chronos->restart();
        }
    }
    
    // Fungsi debug untuk menampilkan status saat ini
    void debugCurrentState() {
        Serial.println("\n============ CHRONOS BLE STATUS ============");
        Serial.printf("Connected: %s\n", isConnected() ? "YES" : "NO");
        Serial.printf("Navigation Active: %s\n", _isNavigating ? "YES" : "NO");
        Serial.printf("BLE Address: %s\n", _address.c_str());
        
        // Jika terhubung, coba ambil data navigation dari library
        if (chronos != nullptr && chronos->isConnected()) {
            Navigation nav = chronos->getNavigation();
            
            // Memperbarui data dari library sesuai urutan baru
            _navData.active = nav.active;
            _navData.isNavigation = nav.isNavigation;
            _navData.hasIcon = nav.hasIcon;
            _navData.iconCRC = nav.iconCRC;
            _navData.distance = nav.distance;
            _navData.duration = nav.duration;
            _navData.eta = nav.eta;
            _navData.directions = nav.directions;
            _navData.title = nav.title;
            _navData.speed = nav.speed;
            _isNavigating = nav.active;
            
            // Menyalin data ikon jika ada
            if (nav.hasIcon) {
                memcpy(_navData.icon, nav.icon, ICON_DATA_SIZE);
                Serial.println("Copied icon data from library cache");
            }
            
            Serial.println("\nFetched navigation data from library cache");
        }
        
        Serial.println("\n----- NAVIGATION DATA -----");
        Serial.printf("Active: %s\n", _navData.active ? "YES" : "NO");
        Serial.printf("HasIcon: %s\n", _navData.hasIcon ? "YES" : "NO");
        Serial.printf("IconCRC: 0x%08X\n", _navData.iconCRC);
        Serial.printf("Title: %s\n", _navData.title.c_str());
        Serial.printf("Distance: %s\n", _navData.distance.c_str());
        Serial.printf("Duration: %s\n", _navData.duration.c_str());
        Serial.printf("ETA: %s\n", _navData.eta.c_str());
        Serial.printf("Directions: %s\n", _navData.directions.c_str());
        Serial.println("===========================================");
    }
    
    static ChronosManager& getInstance() {
        static ChronosManager instance;
        return instance;
    }
};

#endif // CHRONOS_MANAGER_H
