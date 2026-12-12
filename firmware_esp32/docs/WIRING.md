# Wiring & Integrasi Hardware

Firmware ini mengasumsikan wiring pada skema referensi: ESP32 DevKit,
MFRC522, LCD 20×4 I2C, buzzer, dan LED RGB (merah + hijau).

---

## 1. Tabel koneksi

### MFRC522 (SPI)

| MFRC522 | ESP32 | Catatan |
|---|---|---|
| SDA / SS | GPIO5 | Chip select |
| SCK | GPIO18 | VSPI SCK |
| MOSI | GPIO23 | VSPI MOSI |
| MISO | GPIO19 | VSPI MISO |
| IRQ | — | Tidak dipakai (firmware polling) |
| GND | GND | |
| RST | GPIO2 | |
| 3.3V | **3V3** | **Bukan 5V** |

RC522 bekerja pada **3.3 V**. Memberi 5 V dapat merusak modul dan
membahayakan GPIO ESP32.

### LCD 20×4 I2C (PCF8574 backpack)

| LCD | ESP32 | Catatan |
|---|---|---|
| GND | GND | |
| VCC | 5 V (VIN) | Sebagian besar backpack butuh 5 V |
| SDA | GPIO21 | |
| SCL | GPIO22 | |

Backpack PCF8574 menarik SDA/SCL ke VCC modul (5 V). Bila modul tidak
memakai level shifter, gunakan modul yang kompatibel 3.3 V atau tambahkan
level shifter dua arah. Banyak modul bekerja tanpa masalah, tetapi ini
risiko jangka panjang pada GPIO ESP32.

Alamat I2C default `0x27`. Bila LCD blank, coba `0x3F`:

```cpp
// platformio.ini
build_flags = ${env.build_flags} -DLCD_I2C_ADDRESS=0x3F
```

### Buzzer

| Buzzer | ESP32 | Catatan |
|---|---|---|
| + | GPIO12 | Lihat peringatan strapping |
| − | GND | |

**Peringatan GPIO12.** GPIO12 (MTDI) menentukan tegangan flash saat boot.
Jika pin ini HIGH ketika boot, board bisa gagal boot / flash rusak.
Buzzer aktif dua kaki (aktif-HIGH) akan mengambang HIGH bila tidak diberi
pull-down.

Pilihan aman:

1. Pasang resistor **10 kΩ dari GPIO12 ke GND**.
2. Gunakan transistor NPN low-side (`GPIO12 → 1 kΩ → basis`, kolektor ke
   buzzer, emitor ke GND, buzzer ke 3.3 V) sehingga pin tidak dibebani.
3. Pindahkan buzzer ke **GPIO25** atau **GPIO26**:

   ```cpp
   #define PIN_BUZZER 25
   ```

Untuk passive buzzer, set `BUZZER_PASSIVE=1`. Firmware memakai LEDC
(channel 2, 2.3 kHz) sehingga buzzer pasif berbunyi dengan nada. Untuk
active buzzer, cukup level HIGH/LOW.

### LED RGB (merah + hijau)

| Kanal | ESP32 | Resistor |
|---|---|---|
| Merah | GPIO13 | 220–330 Ω seri |
| Hijau | GPIO14 | 220–330 Ω seri |
| Biru | — | tidak dipakai |
| Common | GND (common cathode) atau 3.3 V (common anode) | |

Set polaritas sesuai LED:

```cpp
#define RGB_COMMON_ANODE 1   // common anode
#define RGB_COMMON_ANODE 0   // common cathode (default)
```

Firmware memakai PWM 5 kHz / 8-bit (LEDC channel 0 & 1), sehingga
kecerahan dapat diatur tanpa mengubah pola.

**Resistor wajib.** LED yang disambung langsung ke GPIO akan menarik arus
berlebih dan dapat merusak pin.

---

## 2. Catu daya

| Komponen | Perkiraan arus |
|---|---|
| ESP32 (Wi-Fi aktif) | 120–250 mA (spike hingga 500 mA) |
| RC522 | 26 mA (13–26 mA idle, hingga 100 mA saat transmit) |
| LCD + backpack | 20–30 mA (backlight) |
| LED | 10–20 mA |
| Buzzer aktif | 15–30 mA |
| **Total** | **± 250–400 mA** |

Gunakan adaptor **5 V ≥ 1 A** ke pin VIN/5V. Jangan memberi daya RC522
dari 5 V. Bila board dihubungkan ke PC via USB saat flashing, cukup untuk
uji, tetapi gunakan adaptor saat operasi normal agar tidak brownout.

**Gejala brownout:** ESP32 restart berulang, LCD berkedip, "Brownout
detector was triggered" di serial. Solusi: adaptor lebih kuat, kapasitor
100 µF di dekat VIN, kabel lebih tebal.

---

## 3. Layout fisik

- Tempatkan RC522 di luar casing logam. Antena RFID terganggu logam dan
  ponsel.
- Jauhkan kabel SPI dari kabel daya buzzer untuk mengurangi noise.
- Jarak baca kartu: 1–3 cm (bergantung ukuran kartu).
- Arahkan LED agar terlihat dari posisi pengguna.
- LCD jangan terkena sinar matahari langsung — kontras menurun.

---

## 4. Diagram ASCII

```
                      +-------------------------+
                      |                         |
            3.3V -----| 3V3                 VIN |----- 5V adaptor
             GND -----| GND                 GND |----- GND
                      |                         |
  RC522.SDA --- GPIO5 |                         | GPIO21 --- LCD.SDA
  RC522.RST --- GPIO2 |        ESP32            | GPIO22 --- LCD.SCL
  RC522.SCK -- GPIO18 |      (DevKit)           |
  RC522.MOSI - GPIO23 |                         | GPIO13 --[330]- LED.R
  RC522.MISO - GPIO19 |                         | GPIO14 --[330]- LED.G
  RC522.3V3 ----------| 3V3                     | GPIO12 --[R 10k]- GND
  RC522.GND ----------| GND                     |        --[base]-Q1--- Buzzer
                      +-------------------------+
```

---

## 5. Uji wiring sebelum upload

1. Catu daya saja (belum flash): pastikan tidak ada komponen panas dan
   LCD menyalakan backlight.
2. Upload firmware: pesan `RFID RC522 Tidak terdeteksi` muncul jika SPI
   salah.
3. Monitor serial 115200 baud: versi firmware tercetak saat boot.
4. Cek halaman konfigurasi AP untuk memastikan Wi-Fi + LCD jalan.
