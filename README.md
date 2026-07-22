# Smart Home Security & Automation — v2 (revisi)

Console web + firmware ESP32 untuk sistem monitoring & kontrol smart home.

## Perubahan dari versi sebelumnya

**Perbaikan teknis (bug yang bisa gagal saat demo):**
- Dashboard di folder `data/` sekarang benar-benar di-*serve* oleh ESP32 lewat **LittleFS**. Sebelumnya ESP32 memakai HTML lain yang tertanam di kode (`INDEX_HTML`), jadi dashboard bagus di folder `web/` lama tidak pernah muncul.
- `Servo.h` diganti ke **ESP32Servo** — library Servo bawaan Arduino tidak kompatibel dengan ESP32 dan akan gagal compile.
- `lcd.printf()` diganti `snprintf()` + `lcd.print()` — banyak versi `LiquidCrystal_I2C` tidak punya method `printf`.
- Ditambahkan `mDNS` supaya bisa diakses lewat `http://smarthome.local/` tanpa perlu cek IP di serial monitor.
- Endpoint API dirapikan: `/api/status`, `/api/history`, `/api/control` (sebelumnya `/status`, `/control`).
- **(Revisi)** Perbaikan `server.serveStatic("/", LittleFS, "/").setDefaultFile(...)` yang gagal compile — method itu hanya ada di `ESPAsyncWebServer`, bukan di `WebServer.h` yang dipakai proyek ini. Diganti dengan handler `/` khusus yang membaca `index.html` dari LittleFS secara manual.

**Fitur baru (menutup celah di rubrik penilaian):**
- **Mode Keamanan (arm/disarm)** dari dashboard — kalau nonaktif, gerakan PIR tidak memicu alarm.
- **Slider ambang gelap** untuk lampu otomatis (`0–4095`), bukan nilai tetap di kode.
- **Grafik riwayat** (sparkline) suhu & cahaya dari endpoint `/api/history` (30 sampel terakhir, interval 15 detik).
- **Cermin layar LCD** di dashboard — teks yang tampil di LCD fisik direplikasi persis di web.
- Indikator **status koneksi** (terhubung/terputus) dan kontrol otomatis ter-disable saat ESP32 tidak terjangkau.

## Struktur folder

```
esp32_smart_home_security/
  esp32_smart_home_security.ino   <- firmware, upload lewat Arduino IDE
  data/
    index.html
    style.css
    script.js
```

Folder `data/` harus persis bernama itu dan berada **di dalam folder sketch** (folder dengan nama sama seperti file `.ino`) — ini konvensi wajib untuk plugin upload LittleFS/SPIFFS.

## Library yang dibutuhkan

Install lewat *Sketch > Include Library > Manage Libraries*:
- `DHT sensor library` (Adafruit)
- `LiquidCrystal I2C` (Frank de Brabander / Marco Schwartz — versi manapun, karena kode sudah tidak pakai `printf`)
- `ESP32Servo` — **bukan** `Servo` bawaan Arduino
- Board package **ESP32 by Espressif Systems** (sudah termasuk `WiFi.h`, `WebServer.h`, `LittleFS.h`, `ESPmDNS.h`)

## Cara upload

1. Buka `esp32_smart_home_security.ino` di Arduino IDE.
2. Edit `ssid` dan `password` sesuai WiFi kamu.
3. Install ekstensi **arduino-littlefs-upload**: unduh `.vsix` terbaru dari [halaman rilis](https://github.com/earlephilhower/arduino-littlefs-upload/releases), taruh di folder `~/.arduinoIDE/plugins/` (Mac/Linux) atau `%USERPROFILE%\.arduinoIDE\plugins\` (Windows), lalu restart Arduino IDE sepenuhnya.
4. Buka **project ini** dari folder hasil extract (jangan pakai sketch kosong bawaan), pilih board & port yang benar, tutup Serial Monitor kalau terbuka, lalu tekan `Ctrl+Shift+P` → jalankan **"Upload LittleFS to Pico/ESP8266/ESP32"**. Ini yang mengirim isi folder `data/` ke ESP32.
5. Upload sketch `.ino` seperti biasa.
6. Buka Serial Monitor (115200 baud) untuk melihat IP, atau langsung akses `http://smarthome.local/`.

## Wiring (ringkas)

| Komponen        | Pin ESP32 |
|------------------|-----------|
| DHT11            | GPIO 4    |
| LDR (analog)     | GPIO 34   |
| PIR              | GPIO 14   |
| LED indikator    | GPIO 2    |
| Relay lampu      | GPIO 15   |
| Buzzer aktif     | GPIO 27   |
| Servo SG90       | GPIO 13   |
| LCD 16x2 I2C     | SDA/SCL (GPIO 21/22 default) |

> Catatan: diagram wiring visual (Fritzing/foto rangkaian) dan laporan PDF (skema + penjelasan logika) belum termasuk di paket ini — itu bagian terpisah yang wajib dilampirkan sesuai rubrik penilaian (15% dari nilai UAS).
