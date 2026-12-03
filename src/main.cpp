#include <Arduino.h>
#include <esp_system.h>
#include <esp_core_dump.h>
#include <vector>
#include "Config.h"
#include "LGFX_Config.h"
#include "LVGL_Config.h"
#include "VietnameseFonts.h"
#include "NavigationManagerLVGL.h"
#include "BLEStatusOverlay.h"
#include "WhatsAppOverlay.h"
#include "WebControl.h"
#include "HomeScreenLGFX.h"

int weatherTemp = 29;
String weatherDesc = "Berawan";

// ===== CONFIG =====
namespace Config {
  // Tampilan
  constexpr uint8_t DISPLAY_ROTATION = 0;  // Menyesuaikan rotation untuk ST7789 1.3"
  constexpr uint8_t FRAME_DELAY_MS = 100;
  constexpr unsigned long NAV_IDLE_TIMEOUT_MS = 10000;
  
  // GPIO dan sensor
  constexpr uint8_t BUTTON_PIN = 1;
  constexpr uint8_t DEBOUNCE_TIME_MS = 15;
  constexpr uint16_t HOLDING_TIME_MS = 400;
  
  // Menambahkan konfigurasi untuk pemisahan input processing
  constexpr bool PRIORITIZE_INPUT = true;
  constexpr unsigned long INPUT_CHECK_INTERVAL = 5;
  
  // LVGL update interval
  constexpr uint16_t LVGL_UPDATE_INTERVAL = 5; // ms
}

// ===== TIPE DATA =====
typedef struct _VideoInfo {
  const uint8_t* const* frames;
  const uint16_t* frames_size;
  uint16_t num_frames;
  uint8_t audio_idx;
} VideoInfo;

// ===== DEKLARASI VIDEO =====
#include "full1.h"

// ===== BUTTON STATE MACHINE =====
enum class ButtonState {
  IDLE,
  PRESSED,
  HELD,
  RELEASED_SHORT,
  RELEASED_HOLD
};

// ===== PLAYER MODE =====
enum class PlayerMode {
  STOPPED,
  PLAYING,
  PAUSED,
  NAVIGATING,
  HOME          // tampilkan jam besar + kotak musik (tanpa video)
};

// ===== INPUT MANAGER =====
class InputManager {
private:
  ButtonState _buttonState = ButtonState::IDLE;
  unsigned long _buttonPressTime = 0;
  unsigned long _lastButtonReleaseTime = 0;
  int _lastReading = HIGH;
  unsigned long _lastDebounceTime = 0;
  unsigned long _lastUpdateTime = 0;
  
  // Status tombol fisik
  bool _physicalButtonState = false; // LOW (ditekan) = true, HIGH (dilepas) = false
  
public:
  void init() {
    pinMode(Config::BUTTON_PIN, INPUT_PULLUP);
    _lastUpdateTime = millis();
  }
  
  // Pembaruan cepat - hanya membaca status tombol
  void quickUpdate() {
    unsigned long now = millis();
    if (now - _lastUpdateTime >= Config::INPUT_CHECK_INTERVAL) {
      _lastUpdateTime = now;
      
      // Membaca status tombol fisik (dibalik karena INPUT_PULLUP)
      bool newButtonState = (digitalRead(Config::BUTTON_PIN) == LOW);
      
      // Jika status berubah, perbarui waktu debounce
      if (newButtonState != _physicalButtonState) {
        _lastDebounceTime = now;
      }
      _physicalButtonState = newButtonState;
    }
  }
  
  // Pembaruan penuh - memproses state machine
  void update() {
    quickUpdate(); // Memastikan data terbaru
    processButton();
  }
  
  ButtonState getButtonState() {
    ButtonState currentState = _buttonState;
    
    // Reset transient states
    if (_buttonState == ButtonState::RELEASED_SHORT || _buttonState == ButtonState::RELEASED_HOLD) {
      _buttonState = ButtonState::IDLE;
    }
    
    return currentState;
  }

private:
  // Memproses status tombol berdasarkan _physicalButtonState
  void processButton() {
    unsigned long now = millis();
    
    // Hanya memproses setelah melewati waktu debounce
    if (now - _lastDebounceTime <= Config::DEBOUNCE_TIME_MS) {
      return;
    }
    
    // Memproses status tombol berdasarkan _physicalButtonState
    if (_physicalButtonState) {  // Tombol sedang ditekan
      if (_buttonState == ButtonState::IDLE) {
        _buttonState = ButtonState::PRESSED;
        _buttonPressTime = now;
        Serial.println("Button pressed");
      }
      else if (_buttonState == ButtonState::PRESSED && 
               now - _buttonPressTime >= Config::HOLDING_TIME_MS) {
        _buttonState = ButtonState::HELD;
        Serial.println("Button hold detected");
      }
    }
    else {  // Tombol sedang dilepas
      if (_buttonState == ButtonState::PRESSED) {
        if (now - _buttonPressTime < Config::HOLDING_TIME_MS) {
          _buttonState = ButtonState::RELEASED_SHORT;
          _lastButtonReleaseTime = now;
          Serial.println("Button released (short press)");
        } else {
          _buttonState = ButtonState::RELEASED_HOLD;
          _lastButtonReleaseTime = now;
          Serial.println("Button released (after hold)");
        }
      }
      else if (_buttonState == ButtonState::HELD) {
        _buttonState = ButtonState::RELEASED_HOLD;
        _lastButtonReleaseTime = now;
        Serial.println("Button released (after hold)");
      }
    }
  }

public:
  static InputManager& getInstance() {
    static InputManager instance;
    return instance;
  }
};

// ===== VIDEO PLAYER =====
class VideoPlayer {
private:
  std::vector<VideoInfo*> _videos;
  uint8_t _currentIndex = 0;
  uint16_t _currentFrame = 0;
  PlayerMode _currentMode = PlayerMode::STOPPED;
  unsigned long _lastFrameTime = 0;
  bool _navAlertShown = false;
  unsigned long _navIdleStartTime = 0;
  bool _navIdleTimerActive = false;
  bool _webOverride = false;

  // Siklus IDLE_VIDEO (1 putaran) <-> HOME (15 detik) saat musik aktif
  unsigned long _homeStartTime = 0;
  bool _homeTimerActive = false;
  bool _cycleJustCompleted = false;
  
public:
  VideoPlayer() {
    // Video idle tunggal (full1.h), diputar berulang
    _videos = {
      &full1
    };
    
    // Mulai dengan video pertama
    _currentIndex = 0;
    
    Serial.printf("Loaded %d video files\n", (int)_videos.size());
    for(int i = 0; i < _videos.size(); i++) {
      Serial.printf("Video %d: %d frames, audio track %d\n", 
                   i, _videos[i]->num_frames, _videos[i]->audio_idx);
    }
  }
  
  void init() {
    // Menginisialisasi dengan layar hitam, lalu otomatis mulai memutar video
    LGFX_Device* tft = LVGL_Display::getInstance().getTft();
    tft->fillScreen(TFT_BLACK);
    
    // Otomatis mulai memutar video saat booting
    _currentMode = PlayerMode::PLAYING;
    _currentIndex = 0;
    _currentFrame = 0;
    _lastFrameTime = millis();
    LVGL_Display::getInstance().setBacklight(true);
    
    Serial.println("Player initialized and automatically started playback");
  }
  
  void update() {
    // Memastikan selalu memperbarui input dengan cepat sebelum melakukan hal lain
    InputManager::getInstance().quickUpdate();
    
    // Memeriksa status navigasi
    checkNavigationMode();
    
    // Jika sedang dalam mode navigasi layar penuh, prioritaskan menampilkan navigasi
    if (_currentMode == PlayerMode::NAVIGATING) {
      return;
    }
    
    // Memproses input tombol
    handleButtonInput();
    
    // Hanya perbarui frame jika PLAYING dan popup notifikasi tidak aktif.
    // Video digambar langsung via LovyanGFX; menggambar frame saat LVGL
    // mem-flush popup akan menyebabkan tearing/glitch.
    if (_currentMode == PlayerMode::PLAYING &&
        !WhatsAppOverlay::getInstance().isShowing()) {
      unsigned long currentTime = millis();
      
      if (currentTime - _lastFrameTime >= Config::FRAME_DELAY_MS) {
        _lastFrameTime = currentTime;
        
        // Menampilkan frame saat ini
        LGFX_Device* tft = LVGL_Display::getInstance().getTft();
        const uint8_t* jpg_data = (const uint8_t*)pgm_read_ptr(&getCurrentVideo()->frames[_currentFrame]);
        uint16_t jpg_size = pgm_read_word(&getCurrentVideo()->frames_size[_currentFrame]);
        uint8_t dbgVideo = _currentIndex;
        uint16_t dbgFrame = _currentFrame;
        bool ok = tft->drawJpg(jpg_data, jpg_size, 0, 0);
        if (!ok || dbgFrame < 2) {
          Serial.printf("V%u F%u size=%u ok=%d head=%02X%02X%02X%02X\n",
                        dbgVideo, dbgFrame, jpg_size, ok ? 1 : 0,
                        jpg_data[0], jpg_data[1], jpg_data[2], jpg_data[3]);
        }
        
        // Menambah indeks frame
        _currentFrame++;
        if (_currentFrame >= getCurrentVideo()->num_frames) {
          // Beralih ke video berikutnya, jika daftar habis kembali ke video pertama
          _currentFrame = 0;
          _currentIndex = (_currentIndex + 1) % _videos.size();
          _cycleJustCompleted = true;

          // Satu siklus penuh selesai. Bila ada musik aktif (dan tanpa
          // navigasi), pindah ke HOME tanpa memotong video.
          bool navActive = ChronosManager::getInstance().isNavigating();
          bool musicActive = hasActiveMusic();
          Serial.printf("[STATE] idle: hasMusic=%d navActive=%d cycleDone=%d\n",
                        musicActive ? 1 : 0, navActive ? 1 : 0, 1);
          if (_currentMode == PlayerMode::PLAYING && musicActive && !navActive) {
            enterHome("idle video cycle complete");
          }
        }
        
        // Memperbarui input dengan cepat setelah menggambar frame
        InputManager::getInstance().quickUpdate();
      }
    }
  }
  
  // Mengatur mode pemutaran saat ini
  void setMode(PlayerMode mode) {
    if (_currentMode != mode) {
      Serial.printf("Changing player mode from %d to %d\n", (int)_currentMode, (int)mode);
      _currentMode = mode;
      
      if (mode == PlayerMode::STOPPED) {
        clearScreen(); // Membersihkan layar menjadi hitam
      } else if (mode == PlayerMode::PLAYING || mode == PlayerMode::HOME) {
        LVGL_Display::getInstance().setBacklight(true);
      } else if (mode == PlayerMode::NAVIGATING) {
        // Membersihkan layar menjadi hitam sebelum beralih ke layar navigation
        LGFX_Device* tft = LVGL_Display::getInstance().getTft();
        tft->fillScreen(TFT_BLACK);
        
        // Memastikan backlight menyala
        LVGL_Display::getInstance().setBacklight(true);
        
        // Memastikan LVGL diperbarui
        LVGL_Display::getInstance().update();
      }
    }
  }
  
  // Mengambil mode pemutaran saat ini
  PlayerMode getMode() {
    return _currentMode;
  }

  // Mengatur mode dari halaman web kontrol.
  void setWebMode(int mode) {
    extern bool navigationInitialized;
    if (!navigationInitialized) {
      return;
    }

    auto& navManager = NavigationManagerLVGL::getInstance();

    switch (mode) {
      case 0: // Auto: kembalikan kontrol ke logika BLE/musik/navigasi.
        _webOverride = false;
        _navIdleTimerActive = false;
        _homeTimerActive = false;
        Serial.println("[WEB] mode AUTO");
        break;

      case 1: // Video idle.
        _webOverride = true;
        enterVideoLoop("web");
        Serial.println("[WEB] mode VIDEO");
        break;

      case 2: // Jam / HOME.
        _webOverride = true;
        enterHome("web");
        Serial.println("[WEB] mode JAM");
        break;

      case 3: // Paksa layar navigasi.
        _webOverride = true;
        setMode(PlayerMode::NAVIGATING);
        navManager.setHomeMode(false);
        navManager.setDisplaySuspended(false);
        ensureFullscreen(navManager);
        navManager.drawFullscreenNavigation(ChronosManager::getInstance().getNavData());
        Serial.println("[WEB] mode NAVIGASI");
        break;

      case 4:
        Serial.println("[WEB] restart");
        ESP.restart();
        break;

      default:
        break;
    }
  }
  
private:
  // Sumber status musik (sama dengan UI): judul ada & tidak pause.
  bool hasActiveMusic() {
    return ChronosManager::getInstance().hasActiveMusic();
  }

  // Pastikan layar navigasi dalam mode FULLSCREEN.
  void ensureFullscreen(NavigationManagerLVGL& navManager) {
    if (navManager.getNavigationMode() == NavigationMode::NAV_DISABLED) {
      navManager.toggleNavigationMode(); // NAV_DISABLED -> BACKGROUND
    }
    if (navManager.getNavigationMode() == NavigationMode::BACKGROUND) {
      navManager.toggleNavigationMode(); // BACKGROUND -> FULLSCREEN
    }
  }

  // Masuk ke HOME (jam besar + kotak musik) dan tampilkan layar navigasi.
  void enterHome(const char* reason) {
    PlayerMode prev = _currentMode;
    _homeStartTime = millis();
    _homeTimerActive = true;
    _cycleJustCompleted = false;

    auto& navManager = NavigationManagerLVGL::getInstance();
    navManager.setHomeMode(true);
    setMode(PlayerMode::HOME);

    Serial.printf("[STATE] %d -> HOME (%s), tampil %lus\n", (int)prev, reason,
                  (unsigned long)(Config::HOME_DISPLAY_MS / 1000));
  }

  // Masuk mode video idle (loop 1 siklus).
  void enterVideoLoop(const char* reason) {
    PlayerMode prev = _currentMode;
    _homeTimerActive = false;
    _cycleJustCompleted = false;

    auto& navManager = NavigationManagerLVGL::getInstance();
    navManager.setHomeMode(false);
    NavigationManagerLVGL::getInstance().setDisplaySuspended(true);

    if (_currentMode != PlayerMode::PLAYING) {
      setMode(PlayerMode::PLAYING);
      Serial.printf("[STATE] %d -> PLAYING/IDLE_VIDEO (%s)\n", (int)prev, reason);
    }
  }

  // Memeriksa status navigasi + musik, mengelola transisi state.
  void checkNavigationMode() {
    static unsigned long lastCheckTime = 0;

    // Hanya memeriksa setiap 500ms
    unsigned long currentTime = millis();
    if (currentTime - lastCheckTime < 500) {
      return;
    }
    lastCheckTime = currentTime;

    // Memeriksa dengan aman - menggunakan variabel statis dari loop()
    extern bool navigationInitialized;
    if (!navigationInitialized) {
      return; // Jika belum diinisialisasi, lakukan apa pun
    }

    if (_webOverride) {
      return;
    }

    auto& navManager = NavigationManagerLVGL::getInstance();
    auto& chronosManager = ChronosManager::getInstance();

    bool isConnectedToBLE = chronosManager.isConnected();
    bool isNavigationActive = chronosManager.isNavigating();
    bool musicActive = chronosManager.hasActiveMusic();

    // Mencetak debug setiap 10 detik untuk memastikan status
    static unsigned long lastDebugTime = 0;
    if (currentTime - lastDebugTime > 10000) {
      lastDebugTime = currentTime;
      Serial.printf("BLE: %s, Nav: %s, Music: %s, NavMode: %d, PlayerMode: %d\n",
                    isConnectedToBLE ? "Connected" : "Disconnected",
                    isNavigationActive ? "Active" : "Inactive",
                    musicActive ? "Playing" : "None",
                    (int)navManager.getNavigationMode(),
                    (int)_currentMode);
    }

    // ---- BLE terputus: video idle loop biasa ----
    if (!isConnectedToBLE) {
      _navIdleTimerActive = false;
      _homeTimerActive = false;
      _cycleJustCompleted = false;

      if (_currentMode != PlayerMode::PLAYING) {
        setMode(PlayerMode::PLAYING);
        Serial.println("State: BLE terputus -> PLAYING/IDLE_VIDEO");
      }

      navManager.setHomeMode(false);
      if (navManager.getNavigationMode() != NavigationMode::NAV_DISABLED) {
        navManager.toggleNavigationMode();
      }
      navManager.setDisplaySuspended(true);
      return;
    }

    // ---- Navigasi aktif: prioritas tertinggi, batalkan semua timer ----
    if (isNavigationActive) {
      _navIdleTimerActive = false;
      _homeTimerActive = false;
      _cycleJustCompleted = false;

      if (_currentMode != PlayerMode::NAVIGATING) {
        setMode(PlayerMode::NAVIGATING);
        Serial.println("[STATE] -> NAVIGATING (navigasi aktif)");
      }

      navManager.setHomeMode(false);
      navManager.setDisplaySuspended(false);
      ensureFullscreen(navManager);
      navManager.drawFullscreenNavigation(chronosManager.getNavData());
      return;
    }

    // ---- Musik mulai / ganti lagu: langsung tampil HOME (jam + kotak musik) ----
    // Tanpa ini kotak musik baru terlihat setelah 1 siklus video penuh (~56 dtk).
    static bool lastMusicActive = false;
    static String lastMusicKey = "";
    static unsigned long lastMusicSeenTime = 0;
    if (musicActive) {
      lastMusicSeenTime = currentTime;
      MusicInfo music = chronosManager.getMusicInfo();
      String musicKey = music.title + "|" + music.artist;
      if (!lastMusicActive || musicKey != lastMusicKey) {
        lastMusicActive = true;
        lastMusicKey = musicKey;
        if (_currentMode != PlayerMode::HOME) {
          enterHome("musik mulai/ganti lagu");
          return;
        }
      }
    } else {
      lastMusicActive = false;
      lastMusicKey = "";
    }

    // ---- Navigasi tidak aktif + musik aktif: siklus video <-> HOME ----
    if (musicActive) {
      _navIdleTimerActive = false;

      if (_currentMode == PlayerMode::HOME) {
        if (_homeTimerActive && currentTime - _homeStartTime >= Config::HOME_DISPLAY_MS) {
          enterVideoLoop("HOME 15s selesai");
        }
        return;
      }

      if (_currentMode != PlayerMode::PLAYING) {
        // Sedang di layar tunggu / state lain: mulai siklus video dari awal.
        enterVideoLoop("musik aktif, mulai siklus video");
      } else {
        navManager.setDisplaySuspended(true);
      }
      return;
    }

    // ---- Navigasi tidak aktif + tidak ada musik: perilaku lama ----
    if (_currentMode == PlayerMode::HOME) {
      // Beri tenggang singkat: metadata musik kadang kosong sesaat saat update.
      if (currentTime - lastMusicSeenTime < 3000) {
        return;
      }

      // Musik berhenti saat di HOME: kembali ke video.
      _homeTimerActive = false;
      _cycleJustCompleted = false;
      enterVideoLoop("musik berhenti saat di HOME");
      return;
    }

    _homeTimerActive = false;
    _cycleJustCompleted = false;

    if (!_navIdleTimerActive) {
      _navIdleTimerActive = true;
      _navIdleStartTime = currentTime;

      if (_currentMode != PlayerMode::NAVIGATING) {
        setMode(PlayerMode::NAVIGATING);
      }

      // Layar tunggu: tampilkan HOME tanpa musik bila belum ada.
      navManager.setHomeMode(true);

      Serial.println("State: BLE terhubung, menunggu navigasi maks 10s (HOME)");
    } else if (currentTime - _navIdleStartTime >= Config::NAV_IDLE_TIMEOUT_MS) {
      if (_currentMode != PlayerMode::PLAYING) {
        setMode(PlayerMode::PLAYING);
        Serial.println("State: tidak ada navigasi dalam 10s -> PLAYING/IDLE_VIDEO");
      }
      navManager.setHomeMode(false);
      navManager.setDisplaySuspended(true);
    } else {
      if (_currentMode == PlayerMode::NAVIGATING) {
        navManager.setHomeMode(true);
      }
    }
  }
  
  // Memproses input tombol
  void handleButtonInput() {
    auto& inputManager = InputManager::getInstance();
    ButtonState buttonState = inputManager.getButtonState();
    
    // Tidak ada lagi logika pemrosesan tombol untuk beralih mode navigasi
    // Navigasi berjalan sepenuhnya berdasarkan status koneksi Bluetooth
  }
  
  // Mengambil video saat ini
  VideoInfo* getCurrentVideo() const {
    return _videos[_currentIndex];
  }
  
  // Membersihkan layar menjadi hitam dan mematikan lampu latar
  void clearScreen() {
    LGFX_Device* tft = LVGL_Display::getInstance().getTft();
    tft->fillScreen(TFT_BLACK);
    LVGL_Display::getInstance().setBacklight(false);
  }

public:
  static VideoPlayer& getInstance() {
    static VideoPlayer instance;
    return instance;
  }
};

// Variabel global untuk melacak status inisialisasi Navigation
bool navigationInitialized = false;

static void handleWebCommand(int command) {
  Serial.printf("[WEB] perintah %d\n", command);
  VideoPlayer::getInstance().setWebMode(command);
}

static String webStatusJson() {
  const PlayerMode mode = VideoPlayer::getInstance().getMode();
  const char* modeName = "STOP";
  switch (mode) {
    case PlayerMode::PLAYING: modeName = "VIDEO"; break;
    case PlayerMode::PAUSED: modeName = "PAUSE"; break;
    case PlayerMode::NAVIGATING: modeName = "NAV"; break;
    case PlayerMode::HOME: modeName = "HOME"; break;
    default: break;
  }

  const bool ble = ChronosManager::getInstance().isConnected();
  const bool sta = (WiFi.status() == WL_CONNECTED);
  const bool ap = (WiFi.getMode() == WIFI_AP);
  const char* net = sta ? "STA" : (ap ? "AP" : "OFF");
  String ip = sta ? WiFi.localIP().toString()
                  : (ap ? WiFi.softAPIP().toString() : String("-"));
  const int rssi = sta ? WiFi.RSSI() : 0;

  char json[192];
  snprintf(json, sizeof(json),
           "{\"mode\":\"%s\",\"ble\":%s,\"net\":\"%s\",\"rssi\":%d,"
           "\"ip\":\"%s\",\"heap\":%u,\"uptime\":%lu}",
           modeName, ble ? "true" : "false", net, rssi, ip.c_str(),
           (unsigned)ESP.getFreeHeap(), (unsigned long)(millis() / 1000UL));
  return String(json);
}

static void printCoreDumpSummary() {
#if CONFIG_ESP_COREDUMP_ENABLE_TO_FLASH && CONFIG_ESP_COREDUMP_DATA_FORMAT_ELF
  esp_err_t err = esp_core_dump_image_check();
  if (err == ESP_ERR_NOT_FOUND || err == ESP_ERR_INVALID_SIZE ||
      err == ESP_ERR_INVALID_CRC) {
    Serial.println("[COREDUMP] tidak ada core dump valid");
    return;
  }
  if (err != ESP_OK) {
    Serial.printf("[COREDUMP] cek gagal: %s\n", esp_err_to_name(err));
    return;
  }

  esp_core_dump_summary_t *summary =
      (esp_core_dump_summary_t *)malloc(sizeof(esp_core_dump_summary_t));
  if (summary == nullptr) {
    Serial.println("[COREDUMP] gagal alokasi memori");
    return;
  }

  err = esp_core_dump_get_summary(summary);
  if (err != ESP_OK) {
    Serial.printf("[COREDUMP] baca gagal: %s\n", esp_err_to_name(err));
    free(summary);
    return;
  }

  Serial.println("===== COREDUMP SUMMARY =====");
  Serial.printf("task=%s pc=0x%08X\n", summary->exc_task,
                (unsigned)summary->exc_pc);
  Serial.printf("mcause=0x%08X mtval=0x%08X ra=0x%08X sp=0x%08X\n",
                (unsigned)summary->ex_info.mcause,
                (unsigned)summary->ex_info.mtval,
                (unsigned)summary->ex_info.ra,
                (unsigned)summary->ex_info.sp);
  Serial.printf("app_sha=%s\n", (const char *)summary->app_elf_sha256);
  const uint32_t dumpSize = summary->exc_bt_info.dump_size;
  Serial.printf("stackdump=%u bytes\n", (unsigned)dumpSize);
  for (uint32_t i = 0; i < dumpSize; i += 16) {
    Serial.printf("%08X:", (unsigned)i);
    for (uint32_t j = 0; j < 16 && i + j < dumpSize; j++) {
      Serial.printf(" %02X", summary->exc_bt_info.stackdump[i + j]);
    }
    Serial.println();
  }
  Serial.println("============================");
  free(summary);
#else
  Serial.println("[COREDUMP] ringkasan tidak aktif di build ini");
#endif
}

// ===== PROGRAM ENTRY POINTS =====
void setup() {
  Serial.begin(115200);
  Serial.println("Initializing...");

  // Diagnostik: alasan reset terakhir (panic/WDT/brownout) + log internal LVGL.
  Serial.printf("[BOOT] reset reason: %d\n", (int)esp_reset_reason());
  lv_log_register_print_cb([](const char* buf) {
    Serial.print(buf);
  });

  // Watchdog loop: hang apa pun akan reboot otomatis, bukan diam hitam.
  enableLoopWDT();

  // Menginisialisasi LVGL Display
  LVGL_Display::getInstance().init();
  
  // Menginisialisasi font Vietnam
  VietnameseFonts::init();
  
  Serial.println("Display and fonts initialized");
  
  // Menginisialisasi Input Manager
  InputManager::getInstance().init();
  
  
  // Menginisialisasi video player
  VideoPlayer::getInstance().init();

  HomeScreenLGFX::getInstance().init();

  if (ConfigWeb::ENABLED) {
    WebControl::getInstance().init(
        ConfigWeb::AP_SSID, ConfigWeb::AP_PASSWORD,
        ConfigWeb::STA_SSID, ConfigWeb::STA_PASSWORD,
        WEB_USE_STA != 0, ConfigWeb::STA_CONNECT_TIMEOUT_MS,
        handleWebCommand);
    WebControl::getInstance().setStatusProvider(webStatusJson);
  }

  configTime(ConfigHome::GMT_OFFSET, 0, "pool.ntp.org", "time.google.com");
  
  Serial.println("Initialization complete - system ready");
}

void loop() {
  feedLoopWDT();

  WebControl::getInstance().update();

  static bool coreDumpPrinted = false;
  if (!coreDumpPrinted && millis() >= 6000) {
    coreDumpPrinted = true;
    printCoreDumpSummary();
  }

  // Statistik memori untuk mendeteksi kebocoran/fragmentasi (tiap 60 dtk).
  static unsigned long lastMemLog = 0;
  if (millis() - lastMemLog >= 60000) {
    lastMemLog = millis();
    lv_mem_monitor_t mon;
    lv_mem_monitor(&mon);
    Serial.printf("[MEM] heap=%u min=%u lvgl_used=%u%% frag=%u%% lvgl_free=%u\n",
                  (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMinFreeHeap(),
                  (unsigned)mon.used_pct, (unsigned)mon.frag_pct,
                  (unsigned)mon.free_size);
  }

  // Menginisialisasi Navigation Manager setelah 2 detik dan hanya sekali
  static unsigned long startTime = millis();
  
  if (!navigationInitialized && Config::NAVIGATION_ENABLED && (millis() - startTime >= 2000)) {
    NavigationManagerLVGL::getInstance().init(&LVGL_Display::getInstance());
    BLEStatusOverlay::getInstance().init(LVGL_Display::getInstance().getTft());
    WhatsAppOverlay::getInstance().init();
    Serial.println("Navigation Manager initialized after 2 seconds");
    
    // Memperbarui segera untuk membuat UI
    LVGL_Display::getInstance().update();
    NavigationManagerLVGL::getInstance().update();
    BLEStatusOverlay::getInstance().update();
    
    // Memastikan layar ditampilkan
    LGFX_Device* tft = LVGL_Display::getInstance().getTft();
    tft->display();
    
    navigationInitialized = true;
  }
  
  // Memperbarui LVGL
  static unsigned long lastLvglUpdate = 0;
  unsigned long currentTime = millis();
  if (currentTime - lastLvglUpdate >= Config::LVGL_UPDATE_INTERVAL) {
    lastLvglUpdate = currentTime;
    LVGL_Display::getInstance().update();
  }
  
  // Memperbarui input
  InputManager::getInstance().quickUpdate();
  InputManager::getInstance().update();
  
  if(navigationInitialized)
  {
    // Memperbarui ChronosManager untuk menangani koneksi BLE
    ChronosManager::getInstance().update();
    
    PlayerMode currentMode = VideoPlayer::getInstance().getMode();
    
    // Memperbarui NavigationManagerLVGL untuk menangani status koneksi
    NavigationManagerLVGL::getInstance().update();
    
    // Memperbarui notifikasi status BLE
    BLEStatusOverlay::getInstance().update();
    
    // Jika sedang dalam mode navigasi, beri lebih banyak waktu untuk LVGL
    if (currentMode == PlayerMode::NAVIGATING) {
      // Memastikan LVGL diperbarui beberapa kali
      for (int i = 0; i < 3; i++) {
        LVGL_Display::getInstance().update();
        delay(5); // Memberi lebih banyak waktu untuk LVGL memproses
      }
    }
  }
  
  // Memperbarui video player
  VideoPlayer::getInstance().update();

  if (navigationInitialized) {
    auto& navManager = NavigationManagerLVGL::getInstance();
    if (navManager.isHomeMode()) {
      LVGL_Display::getInstance().setDirectHomeActive(true);
      HomeScreenLGFX::getInstance().show();
      HomeScreenLGFX::getInstance().update();
    } else {
      LVGL_Display::getInstance().setDirectHomeActive(false);
      HomeScreenLGFX::getInstance().hide();
    }
  }

  // Overlay notifikasi WhatsApp: update tiap loop. Kartu dirender di
  // lv_layer_top sehingga selalu berada di atas konten, dan frame video
  // di-pause selama popup tampil (lihat VideoPlayer::update) agar tidak
  // terjadi tabrakan saat flush LVGL dengan gambar JPEG langsung.
  if (navigationInitialized) {
    // DEBUG self-test: tampilkan popup contoh sekali untuk uji jalur render.
    if (ConfigWhatsApp::SELF_TEST) {
      static bool tested = false;
      static unsigned long initTime = millis();
      if (!tested && millis() - initTime >= 8000) {
        tested = true;
        Notification demo;
        demo.icon = ConfigWhatsApp::ICON_ID_WHATSAPP;
        demo.title = "Tes WhatsApp";
        demo.message = "Ini pesan uji coba overlay.";
        WhatsAppOverlay::getInstance().enqueue(demo);
        Serial.println("[WA] self-test popup enqueued");
      }
    }

    WhatsAppOverlay::getInstance().update();
  }
}
