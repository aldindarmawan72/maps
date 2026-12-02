#ifndef NAVIGATION_SCREEN_H
#define NAVIGATION_SCREEN_H

#include <Arduino.h>
#include "LGFX_Config.h"  // Konfigurasi LGFX
#include "ChronosESP32Patched.h" // Untuk mengambil info Navigation
#include "NavColors.h" // Definisi warna untuk Navigation UI

// Ukuran data ikon petunjuk arah dari aplikasi Chronos
#define ICON_DATA_SIZE 288 // 48x48 piksel, 1 bit per piksel = 48*48/8 = 288 byte

// Ikon jam (16x16)
const unsigned char CLOCK_ICON[] PROGMEM = {
    0x00, 0x00, 0x03, 0xC0, 0x0C, 0x30, 0x10, 0x08, 0x20, 0x04, 0x40, 0x02,
    0x40, 0x02, 0x40, 0x02, 0x42, 0x42, 0x42, 0x42, 0x40, 0x02, 0x40, 0x02,
    0x20, 0x04, 0x10, 0x08, 0x0C, 0x30, 0x03, 0xC0
};

// Ikon tujuan (16x16)
const unsigned char PIN_ICON[] PROGMEM = {
    0x01, 0x80, 0x03, 0xC0, 0x07, 0xE0, 0x07, 0xE0, 0x0F, 0xF0, 0x0F, 0xF0,
    0x0F, 0xF0, 0x0F, 0xF0, 0x0F, 0xF0, 0x07, 0xE0, 0x07, 0xE0, 0x03, 0xC0,
    0x03, 0xC0, 0x01, 0x80, 0x01, 0x80, 0x00, 0x00
};

// Kelas untuk menampilkan layar navigasi yang ditingkatkan - desain mengikuti contoh Apple Watch
class NavigationScreen {
private:
    LGFX_Device &_lcd;
    Navigation _navData;
    ChronosESP32Patched* _chronos; // Diubah dari ESP32Time* ke ChronosESP32Patched*
    uint8_t* _iconData; 
    bool _hasValidIcon;
    uint32_t _iconCRC;
    
    // Warna untuk antarmuka
    static constexpr uint16_t COLOR_BLACK = 0x0000;
    static constexpr uint16_t COLOR_WHITE = 0xFFFF;
    static constexpr uint16_t COLOR_RED = 0xF800;
    static constexpr uint16_t COLOR_GREEN = 0x07E0;
    static constexpr uint16_t COLOR_BLUE = 0x001F;
    static constexpr uint16_t COLOR_CYAN = 0x07FF;
    static constexpr uint16_t COLOR_MAGENTA = 0xF81F;
    static constexpr uint16_t COLOR_YELLOW = 0xFFE0;
    static constexpr uint16_t COLOR_GRAY = 0x8410;
    static constexpr uint16_t COLOR_DARKGRAY = 0x4208;
    
    // Metode menggambar ikon navigasi (panah penunjuk arah)
    void drawNavigationIcon(int x, int y) {
        if (!_hasValidIcon || _iconData == nullptr) {
            // Menggambar ikon default jika tidak ada ikon
            _lcd.fillRoundRect(x-24, y-24, 48, 48, 5, COLOR_GREEN);
            _lcd.fillTriangle(x, y-15, x+15, y+10, x-15, y+10, COLOR_BLACK);
            return;
        }
        
        // Menggambar ikon dari data bitmap yang diterima (48x48 piksel, monokrom)
        _lcd.startWrite();
        for (int row = 0; row < 48; row++) {
            for (int col = 0; col < 48; col++) {
                int byteIndex = (row * 48 + col) / 8;
                int bitPos = 7 - ((row * 48 + col) % 8); // Bit MSB first
                
                if (byteIndex < ICON_DATA_SIZE) {
                    bool pixelOn = (_iconData[byteIndex] & (1 << bitPos)) != 0;
                    if (pixelOn) {
                        _lcd.writePixel(x-24+col, y-24+row, COLOR_GREEN);
                    }
                }
            }
        }
        _lcd.endWrite();
    }
    
    // Metode menggambar ikon 16x16
    void drawIcon(int x, int y, const unsigned char* icon, uint16_t color) {
        for (int row = 0; row < 16; row++) {
            for (int col = 0; col < 16; col++) {
                int byteIndex = row * 2 + (col / 8);
                int bitPos = 7 - (col % 8);
                
                bool pixelOn = (icon[byteIndex] & (1 << bitPos)) != 0;
                if (pixelOn) {
                    _lcd.drawPixel(x + col, y + row, color);
                }
            }
        }
    }
    
public:
    NavigationScreen(LGFX_Device &lcd, ChronosESP32Patched* chronos = nullptr) 
        : _lcd(lcd), _chronos(chronos), _hasValidIcon(false), _iconData(nullptr), _iconCRC(0) {
    }
    
    // Memperbarui objek Chronos
    void setChronos(ChronosESP32Patched* chronos) {
        _chronos = chronos;
    }
    
    // Memperbarui data navigasi
    void updateNavigation(const Navigation &navData) {
        _navData = navData;
        
        // Memperbarui status ikon
        _hasValidIcon = navData.hasIcon;
        
        // Jika ikon telah berubah, perbarui data
        if (_hasValidIcon && _iconCRC != navData.iconCRC) {
            _iconData = const_cast<uint8_t*>(navData.icon);
            _iconCRC = navData.iconCRC;
        }
    }
    
    // Menampilkan layar navigasi sesuai desain Apple Watch
    void display() {
        _lcd.fillScreen(COLOR_BLACK);
        
        // Header - Bilah status
        drawHeader();
        
        // Body - Petunjuk navigasi
        drawDirectionContent();
        
        _lcd.display(); // Memperbarui layar
    }
    
    // Menggambar bagian header (bilah status)
    void drawHeader() {
        // 1. Menampilkan ETA di sudut kiri atas
        String etaTime = _navData.eta;
        // Meningkatkan pemrosesan ETA untuk membuang kata "kiến" dan hanya mengambil waktunya
        if (etaTime.indexOf(":") > 0) {
            int colonPos = etaTime.indexOf(":");
            int lastSpacePos = -1;
            for (int i = 0; i < colonPos; i++) {
                if (etaTime.charAt(i) == ' ') {
                    lastSpacePos = i;
                }
            }
            
            if (lastSpacePos >= 0) {
                etaTime = etaTime.substring(lastSpacePos + 1);
            }
            
            int secondColon = etaTime.indexOf(":", colonPos + 1);
            if (secondColon > 0) {
                etaTime = etaTime.substring(0, secondColon);
            }
        }
        
        _lcd.setFont(nullptr); // Menggunakan font default
        _lcd.setTextSize(1);
        _lcd.setTextColor(COLOR_WHITE);
        
        // Format "4:30 PM ETA"
        String formattedETA = etaTime;
        if (etaTime.indexOf(":") > 0) {
            int hour = etaTime.substring(0, etaTime.indexOf(":")).toInt();
            String ampm = (hour >= 12) ? "PM" : "AM";
            if (hour > 12) hour -= 12;
            if (hour == 0) hour = 12;
            formattedETA = String(hour) + etaTime.substring(etaTime.indexOf(":")) + " " + ampm + " ETA";
        } else {
            formattedETA = etaTime + " ETA";
        }
        
        _lcd.setCursor(5, 15);
        _lcd.print(formattedETA);
        
        // 2. Menampilkan waktu saat ini di sudut kanan atas
        String currentTime;
        if (_chronos != nullptr) {
            int hour = _chronos->getHour();
            int min = _chronos->getMinute();
            // Format waktu saat ini "4:04" (tanpa AM/PM)
            currentTime = String(hour) + ":" + (min < 10 ? "0" : "") + String(min);
        } else {
            currentTime = "00:00"; // Nilai default jika tidak ada Chronos
        }
        
        int timeWidth = currentTime.length() * 6; // Perkiraan 6 piksel per karakter dengan textSize 1
        _lcd.setCursor(240 - timeWidth - 5, 15);
        _lcd.print(currentTime);
    }
    
    // Menggambar bagian konten petunjuk (body)
    void drawDirectionContent() {
        _lcd.setFont(nullptr); // Menggunakan font default agar UI mirip Apple Watch
        
        // 1. Menggambar panah penunjuk arah (menggunakan bitmap yang dikirim dari aplikasi Chronos)
        if (_hasValidIcon && _iconData != nullptr) {
            // Menggunakan ikon dari aplikasi Chronos jika ada
            // Menggambar ikon di posisi yang mirip dengan Apple Watch
            _lcd.startWrite();
            for (int row = 0; row < 48; row++) {
                for (int col = 0; col < 48; col++) {
                    int byteIndex = (row * 48 + col) / 8;
                    int bitPos = 7 - ((row * 48 + col) % 8); // Bit MSB first
                    
                    if (byteIndex < ICON_DATA_SIZE) {
                        bool pixelOn = (_iconData[byteIndex] & (1 << bitPos)) != 0;
                        if (pixelOn) {
                            _lcd.writePixel(40 + col, 65 + row, NavColors::AccentHex);
                        }
                    }
                }
            }
            _lcd.endWrite();
        } else {
            // Menggambar panah default jika tidak ada ikon dari aplikasi
            _lcd.fillRoundRect(40, 65, 48, 48, 5, NavColors::AccentHex);
            _lcd.fillTriangle(64, 75, 75, 100, 53, 100, COLOR_BLACK);
        }
        
        // 2. Menampilkan jarak (50 m) di sebelah kanan panah
        String distanceText = _navData.distance;
        _lcd.setTextColor(COLOR_WHITE);
        _lcd.setTextSize(2);
        _lcd.setCursor(140, 95);
        _lcd.print(distanceText);
        
        // 3. Menampilkan petunjuk navigasi
        // "Turn left onto Jalan Sudirman"
        String directionText = _navData.directions;
        
        _lcd.setTextColor(COLOR_WHITE);
        _lcd.setTextSize(1);
        
        // Membagi menjadi beberapa baris jika terlalu panjang
        if (directionText.length() > 28) {
            int spacePos = -1;
            for (int i = 20; i < min(28, (int)directionText.length()); i++) {
                if (directionText.charAt(i) == ' ') {
                    spacePos = i;
                    break;
                }
            }
            
            if (spacePos > 0) {
                String line1 = directionText.substring(0, spacePos);
                String line2 = directionText.substring(spacePos + 1);
                
                // Menggambar baris 1
                int textWidth1 = line1.length() * 6;
                _lcd.setCursor(120 - textWidth1/2, 150);
                _lcd.print(line1);
                
                // Menggambar baris 2
                int textWidth2 = line2.length() * 6;
                _lcd.setCursor(120 - textWidth2/2, 170);
                _lcd.print(line2);
            } else {
                // Jika tidak ditemukan spasi, potong dan tambahkan "..."
                String shortenedText = directionText.substring(0, 25) + "...";
                int textWidth = shortenedText.length() * 6;
                _lcd.setCursor(120 - textWidth/2, 160);
                _lcd.print(shortenedText);
            }
        } else {
            // Menggambar dalam satu baris jika cukup pendek
            int textWidth = directionText.length() * 6;
            _lcd.setCursor(120 - textWidth/2, 160);
            _lcd.print(directionText);
        }
    }
    
    // Menggambar ikon kustom
    void drawCustomIcon(int x, int y, const unsigned char* icon, uint16_t color, int width, int height) {
        for (int row = 0; row < height; row++) {
            for (int col = 0; col < width; col++) {
                int byteIndex = (row * width + col) / 8;
                int bitPos = 7 - ((row * width + col) % 8);
                
                bool pixelOn = (icon[byteIndex] & (1 << bitPos)) != 0;
                if (pixelOn) {
                    _lcd.drawPixel(x + col, y + row, color);
                }
            }
        }
    }
};

#endif // NAVIGATION_SCREEN_H
