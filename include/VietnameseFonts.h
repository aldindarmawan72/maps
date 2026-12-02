#ifndef VIETNAMESE_FONTS_H
#define VIETNAMESE_FONTS_H

#include <Arduino.h>
#include <lvgl.h>          // Include LVGL wrapper first
#include "fonts/local_fonts.h"
#include "NavColors.h"     // Semantic colour tokens for the navigation UI

// Kelas pengelola font bahasa Vietnam
class VietnameseFonts {
private:
    static lv_font_t* _normalFont;
    static lv_font_t* _boldFont;
    static lv_font_t* _semiboldFont;
    static lv_font_t* _semiboldSmallFont;
    static lv_font_t* _numberBoldFont;
    
public:
    // Inisialisasi font-font
    static void init() {
        // Menggunakan font yang sudah dibuat dengan karakter Vietnam lengkap
        _normalFont = get_montserrat_24();
        _boldFont = get_montserrat_bold_32();
        _semiboldFont = get_montserrat_semibold_28();
        _semiboldSmallFont = get_montserrat_semibold_24();
        _numberBoldFont = get_montserrat_number_bold_48();
        
        // Mencetak informasi inisialisasi font
        Serial.println("Vietnamese fonts initialized");
        Serial.println("Using UTF-8 encoding for text");
    }
    
    // Mengambil font biasa
    static lv_font_t* getNormalFont() {
        return _normalFont;
    }
    
    // Mengambil font tebal
    static lv_font_t* getBoldFont() {
        return _boldFont;
    }
    
    // Mengambil font semi-bold
    static lv_font_t* getSemiboldFont() {
        return _semiboldFont;
    }
    
    // Mengambil font semi-bold 24px (digunakan untuk konten petunjuk arah)
    static lv_font_t* getSemiboldSmallFont() {
        return _semiboldSmallFont;
    }
    
    // Mengambil font angka tebal
    static lv_font_t* getNumberBoldFont() {
        return _numberBoldFont;
    }
    
    // Membuat objek teks LVGL dengan font bahasa Vietnam
    static lv_obj_t* createText(lv_obj_t* parent, const char* text, lv_font_t* font, lv_color_t color, lv_align_t align, lv_coord_t x, lv_coord_t y) {
        lv_obj_t* label = lv_label_create(parent);
        
        // Mengatur text mode untuk menangani UTF-8
        lv_label_set_text(label, text);
        
        // Memastikan penggunaan font Montserrat dengan karakter Vietnam lengkap
        lv_obj_set_style_text_font(label, font, LV_PART_MAIN);
        lv_obj_set_style_text_color(label, color, LV_PART_MAIN);
        
        // Mengatur posisi label
        lv_obj_align(label, align, x, y);
        
        return label;
    }
};

// Mendefinisikan variabel statis
lv_font_t* VietnameseFonts::_normalFont = nullptr;
lv_font_t* VietnameseFonts::_boldFont = nullptr;
lv_font_t* VietnameseFonts::_semiboldFont = nullptr;
lv_font_t* VietnameseFonts::_semiboldSmallFont = nullptr;
lv_font_t* VietnameseFonts::_numberBoldFont = nullptr;

#endif // VIETNAMESE_FONTS_H
