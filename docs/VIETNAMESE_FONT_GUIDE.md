## Panduan menampilkan bahasa Vietnam pada layar ST7789 dengan ESP32-C3

### Pendahuluan

Dokumen ini memandu cara menampilkan bahasa Vietnam dengan diakritik lengkap pada layar ST7789 menggunakan ESP32-C3 dengan pustaka LovyanGFX.

### Metode menampilkan bahasa Vietnam

1. **Menggunakan font bahasa Vietnam khusus**
   - Mengonversi font TTF bahasa Vietnam ke format font bitmap
   - Menggunakan alat konversi seperti U8g2 Font Converter, GLCD Font Creator, atau Adafruit GFX Font Converter

2. **Menggunakan karakter pengganti ASCII**
   - Metode ini menggunakan karakter ASCII untuk menggantikan karakter bahasa Vietnam yang berdiakritik
   - Contoh: "á" → "a'", "ê" → "e^", "đ" → "d-"

3. **Integrasi dengan U8g2**
   - Menggunakan pustaka U8g2 bersama LovyanGFX
   - U8g2 mendukung banyak font Unicode termasuk bahasa Vietnam

4. **Menggunakan LVGL (Light and Versatile Graphics Library)**
   - LVGL adalah pustaka grafis yang canggih dan mendukung Unicode secara penuh
   - LVGL dapat diintegrasikan dengan LovyanGFX

### Instalasi

1. **Menambahkan pustaka LovyanGFX** 
   ```ini
   lib_deps = 
       lovyan03/LovyanGFX@1.2.7
   ```

2. **Memasang U8g2 (opsional)**
   ```ini
   lib_deps = 
       lovyan03/LovyanGFX@1.2.7
       olikraus/U8g2@^2.34.22
   ```

3. **Memasang LVGL (opsional)**
   ```ini
   lib_deps = 
       lovyan03/LovyanGFX@1.2.7
       lvgl/lvgl@^8.3.9
   ```

### File dalam proyek

1. **VietnameseFonts.h**
   - Mendefinisikan font dan metode pemrosesan bahasa Vietnam
   - Tabel konversi karakter UTF-8 ke bentuk yang mudah ditampilkan

2. **GFXFontVietnamese.h**
   - Kelas pemrosesan font bahasa Vietnam untuk LovyanGFX
   - Menyediakan metode untuk menggambar string UTF-8

3. **U8g2_LovyanGFX.h**
   - Kelas penghubung U8g2 dengan LovyanGFX
   - Memungkinkan penggunaan font Unicode dari U8g2

### Menggunakan metode karakter pengganti ASCII

```cpp
// Mengonversi string bahasa Vietnam ke format tampilan
String displayText = convertToDisplayText("Tiếng Việt có dấu");
lcd.print(displayText); // Hasil: "Tie^'ng Vie^.t co' da^'u"
```

### Menggunakan font Unicode dengan U8g2

```cpp
#include "U8g2_LovyanGFX.h"

U8g2_for_LovyanGFX u8g2;
LGFX lcd;

void setup() {
  lcd.init();
  u8g2.begin(lcd);
  u8g2.setFont(u8g2_font_unifont_t_vietnamese);
  u8g2.drawUTF8(10, 20, "Tiếng Việt có dấu");
}
```

### Contoh

Lihat file contoh `examples/VietnameseFontExample/VietnameseFontExample.ino` untuk mengetahui cara menggunakan metode menampilkan bahasa Vietnam.

### Sumber referensi

- [LovyanGFX](https://github.com/lovyan03/LovyanGFX)
- [U8g2](https://github.com/olikraus/U8g2)
- [Adafruit GFX Font Converter](https://rop.nl/truetype2gfx/)
- [LVGL](https://lvgl.io/)
- [GLCD Font Creator](https://www.mikroe.com/glcd-font-creator)
