#ifndef WHATSAPP_OVERLAY_H
#define WHATSAPP_OVERLAY_H

#include <Arduino.h>
#include <lvgl.h>
#include "LVGL_Config.h"
#include "Config.h"
#include "NavColors.h"
#include "VietnameseFonts.h"
#include "ChronosESP32Patched.h" // Notification struct

// ============================================================================
// WhatsApp notification overlay (240x240)
// ----------------------------------------------------------------------------
// Menampilkan popup notifikasi WhatsApp selama beberapa detik di atas konten
// yang sedang tampil, lalu hilang otomatis. Notifikasi masuk dari task NimBLE
// BLE dipush ke antrean thread-safe di sini, lalu dikonsumsi di loop utama
// (LVGL hanya boleh disentuh dari loop utama).
// ============================================================================

class WhatsAppOverlay {
private:
    static constexpr uint8_t QUEUE_SIZE = 4;
    static constexpr size_t TEXT_MAX = 160;

    struct Item {
        char title[TEXT_MAX];
        char message[TEXT_MAX];
    };

    Item _queue[QUEUE_SIZE];
    volatile uint8_t _head = 0;
    volatile uint8_t _tail = 0;
    portMUX_TYPE _mux = portMUX_INITIALIZER_UNLOCKED;

    lv_obj_t* _card = nullptr;
    lv_obj_t* _badge = nullptr;
    lv_obj_t* _appLabel = nullptr;
    lv_obj_t* _titleLabel = nullptr;
    lv_obj_t* _messageLabel = nullptr;

    bool _showing = false;
    unsigned long _showStartTime = 0;

    // Antrean untuk menampilkan yang sudah di-dequeue di loop utama.
    Item _current;

    WhatsAppOverlay() {}

    static uint8_t nextIndex(uint8_t i) {
        return (uint8_t)((i + 1) % QUEUE_SIZE);
    }

    void buildUI() {
        if (_card != nullptr) {
            return;
        }

        // Kartu dipasang di layer atas (lv_layer_top), bukan screen baru.
        // Dengan begitu tidak ada pergantian screen dan tidak ada invalidasi
        // seluruh layar yang bisa menimpa frame video LovyanGFX (glitch).
        lv_obj_t* parent = lv_layer_top();
        if (parent == nullptr) {
            Serial.println("[WA] ERROR: lv_layer_top tidak tersedia");
            return;
        }
        lv_obj_set_style_bg_opa(parent, LV_OPA_TRANSP, LV_PART_MAIN);
        lv_obj_clear_flag(parent, LV_OBJ_FLAG_SCROLLABLE);

        // Kartu popup mengambang di bagian atas.
        _card = lv_obj_create(parent);
        lv_obj_set_size(_card, 224, 96);
        lv_obj_set_pos(_card, 8, 12);
        lv_obj_set_style_bg_color(_card, lv_color_hex(NavColors::SurfaceRaisedHex), LV_PART_MAIN);
        lv_obj_set_style_bg_opa(_card, 245, LV_PART_MAIN);
        lv_obj_set_style_radius(_card, 16, LV_PART_MAIN);
        lv_obj_set_style_border_width(_card, 0, LV_PART_MAIN);
        lv_obj_set_style_pad_all(_card, 0, LV_PART_MAIN);
        lv_obj_set_style_shadow_width(_card, 20, LV_PART_MAIN);
        lv_obj_set_style_shadow_opa(_card, 90, LV_PART_MAIN);
        lv_obj_set_style_shadow_color(_card, lv_color_black(), LV_PART_MAIN);
        lv_obj_clear_flag(_card, LV_OBJ_FLAG_SCROLLABLE);

        // Badge hijau WhatsApp.
        _badge = lv_obj_create(_card);
        lv_obj_set_size(_badge, 40, 40);
        lv_obj_set_pos(_badge, 12, 12);
        lv_obj_set_style_bg_color(_badge, lv_color_hex(0x25D366), LV_PART_MAIN);
        lv_obj_set_style_bg_opa(_badge, 255, LV_PART_MAIN);
        lv_obj_set_style_radius(_badge, 12, LV_PART_MAIN);
        lv_obj_set_style_border_width(_badge, 0, LV_PART_MAIN);
        lv_obj_set_style_pad_all(_badge, 0, LV_PART_MAIN);
        lv_obj_clear_flag(_badge, LV_OBJ_FLAG_SCROLLABLE);

        // Inisial "WA" di badge hijau (hindari simbol font yang mungkin absen).
        lv_obj_t* badgeIcon = lv_label_create(_badge);
        lv_obj_set_style_text_font(badgeIcon, VietnameseFonts::getSemiboldSmallFont(), LV_PART_MAIN);
        lv_obj_set_style_text_color(badgeIcon, lv_color_white(), LV_PART_MAIN);
        lv_label_set_text(badgeIcon, "WA");
        lv_obj_center(badgeIcon);

        // Label app "WhatsApp".
        _appLabel = lv_label_create(_card);
        lv_obj_set_pos(_appLabel, 60, 8);
        lv_obj_set_size(_appLabel, 156, 18);
        lv_obj_set_style_text_font(_appLabel, VietnameseFonts::getSemiboldSmallFont(), LV_PART_MAIN);
        lv_obj_set_style_text_color(_appLabel, lv_color_hex(0x25D366), LV_PART_MAIN);
        lv_label_set_long_mode(_appLabel, LV_LABEL_LONG_CLIP);
        lv_label_set_text(_appLabel, "WhatsApp");

        // Judul (nama pengirim).
        _titleLabel = lv_label_create(_card);
        lv_obj_set_pos(_titleLabel, 60, 26);
        lv_obj_set_size(_titleLabel, 156, 22);
        lv_obj_set_style_text_font(_titleLabel, VietnameseFonts::getSemiboldSmallFont(), LV_PART_MAIN);
        lv_obj_set_style_text_color(_titleLabel, lv_color_hex(NavColors::TextPrimaryHex), LV_PART_MAIN);
        lv_label_set_long_mode(_titleLabel, LV_LABEL_LONG_DOT);
        lv_label_set_text(_titleLabel, "");

        // Isi pesan.
        _messageLabel = lv_label_create(_card);
        lv_obj_set_pos(_messageLabel, 12, 52);
        lv_obj_set_size(_messageLabel, 200, 36);
        lv_obj_set_style_text_font(_messageLabel, VietnameseFonts::getNormalFont(), LV_PART_MAIN);
        lv_obj_set_style_text_color(_messageLabel, lv_color_hex(NavColors::TextMutedHex), LV_PART_MAIN);
        lv_label_set_long_mode(_messageLabel, LV_LABEL_LONG_DOT);
        lv_label_set_text(_messageLabel, "");

        lv_obj_add_flag(_card, LV_OBJ_FLAG_HIDDEN);
    }

    static void sanitize(const char* src, char* dst, size_t dstSize) {
        if (dstSize == 0) {
            return;
        }
        if (src == nullptr) {
            dst[0] = '\0';
            return;
        }
        size_t out = 0;
        const uint8_t* p = (const uint8_t*)src;
        bool lastSpace = false;
        while (*p != 0 && out + 1 < dstSize) {
            if (p[0] < 0x20) {
                if (p[0] == '\t' || p[0] == '\r' || p[0] == '\n') {
                    if (!lastSpace) {
                        dst[out++] = ' ';
                        lastSpace = true;
                    }
                }
                p++;
                continue;
            }
            if (p[0] == ' ') {
                if (!lastSpace) {
                    dst[out++] = ' ';
                    lastSpace = true;
                }
                p++;
                continue;
            }
            dst[out++] = (char)p[0];
            lastSpace = false;
            p++;
        }
        while (out > 0 && dst[out - 1] == ' ') {
            out--;
        }
        dst[out] = '\0';
    }

    void renderCurrent() {
        if (_card == nullptr) {
            return;
        }

        lv_label_set_text(_titleLabel, _current.title);
        lv_label_set_text(_messageLabel, _current.message);
        lv_obj_set_pos(_card, 8, 12);
        lv_obj_clear_flag(_card, LV_OBJ_FLAG_HIDDEN);

        // Tanpa animasi slide: di mode video, layer transparan yang bergerak
        // akan menimpa frame JPEG dengan background hitam (smear). Hanya area
        // kartu yang di-flush, bukan seluruh layar.
        lv_refr_now(NULL);
    }

    void hideCard() {
        if (_card != nullptr) {
            lv_obj_add_flag(_card, LV_OBJ_FLAG_HIDDEN);
        }
        _showing = false;
    }

public:
    static WhatsAppOverlay& getInstance() {
        static WhatsAppOverlay instance;
        return instance;
    }

    void init() {
        buildUI();
    }

    // Dipanggil dari callback BLE (task NimBLE). Hanya menyalin teks ke antrean
    // dengan critical section singkat; tidak menyentuh LVGL.
    void enqueue(const Notification& n) {
        Item item;
        sanitize(n.title.c_str(), item.title, sizeof(item.title));
        sanitize(n.message.c_str(), item.message, sizeof(item.message));

        portENTER_CRITICAL(&_mux);
        uint8_t next = nextIndex(_head);
        if (next != _tail) {
            _queue[_head] = item;
            _head = next;
        } else {
            // Antrean penuh: buang yang terlama agar notifikasi terbaru tetap tampil.
            _tail = nextIndex(_tail);
            _queue[_head] = item;
            _head = next;
        }
        portEXIT_CRITICAL(&_mux);
    }

    bool hasPending() {
        portENTER_CRITICAL(&_mux);
        bool pending = (_head != _tail);
        portEXIT_CRITICAL(&_mux);
        return pending;
    }

    // Dipanggil dari loop utama (aman untuk LVGL).
    void update() {
        unsigned long now = millis();
        const unsigned long duration = ConfigWhatsApp::SHOW_DURATION_MS;

        // Selesaikan popup yang sedang tampil.
        if (_showing && now - _showStartTime >= duration) {
            hideCard();
        }

        // Ambil antrean berikutnya bila tidak sedang menampilkan.
        if (!_showing) {
            Item item;
            bool have = false;
            portENTER_CRITICAL(&_mux);
            if (_head != _tail) {
                item = _queue[_tail];
                _tail = nextIndex(_tail);
                have = true;
            }
            portEXIT_CRITICAL(&_mux);

            if (have) {
                _current = item;
                if (_card == nullptr) {
                    buildUI();
                }
                renderCurrent();
                _showing = true;
                _showStartTime = now;
            }
        }
    }

    bool isShowing() {
        return _showing;
    }

    // Kartu berada di lv_layer_top sehingga selalu di atas screen aktif.
    // Dipertahankan agar pemanggil lama tetap kompatibel.
    void ensureOnTop() {}
};

#endif // WHATSAPP_OVERLAY_H
