# Presensiku — Firmware ESP32

Firmware absensi RFID untuk ESP32: membaca kartu MIFARE via MFRC522,
memvalidasi ke backend di VPS, menampilkan hasil di LCD 20×4, dengan
indikator LED merah/hijau dan buzzer.

**Prinsip utama:** absensi **hanya** dicatat oleh server. Saat Wi-Fi atau
VPS tidak tersedia, perangkat menolak kartu dan tidak menyimpan apa pun
secara lokal (tidak ada antrean offline).

---

## 1. Ringkasan fitur

| Fitur | Status |
|---|---|
| State machine 12 state, non-blocking (`millis()`) | ✅ |
| Baca UID MFRC522 + dedupe kartu yang menempel | ✅ |
| LCD 20×4 I2C, hanya menulis baris yang berubah | ✅ |
| LED RGB merah/hijau (common anode/cathode via config) | ✅ |
| Buzzer aktif/pasif, pola terpusat, tanpa blocking | ✅ |
| Health 20 s, heartbeat 60 s, offline > 180 s | ✅ |
| Reconnect otomatis 5 menit dengan AP+STA | ✅ |
| Portal konfigurasi AP (form + captive portal + status polling) | ✅ |
| Verifikasi konfigurasi baru sebelum mengganti yang lama | ✅ |
| NVS untuk kredensial & token, tanpa secret di source | ✅ |
| HTTPS dengan verifikasi sertifikat (tanpa mode insecure) | ✅ |
| Idempotensi transaksi (`transaction_id`) | ✅ |
| Watchdog + pemulihan ERROR → reboot | ✅ |
| 58 tes perilaku (+ ASan/UBSan) + type check platform layer | ✅ |

**Belum diuji di hardware** pada pembuatan firmware ini (lihat
[`docs/TESTING.md`](docs/TESTING.md) §9). Build & flash perlu dijalankan
di mesin yang punya akses ke registry PlatformIO.

---

## 2. Ringkasan wiring

```
ESP32                 MFRC522        LCD 20x4 I2C     Lain-lain
-----                 -------        ------------     ---------
GPIO5  SDA/SS  ---->  SDA/SS
GPIO2  RST     ---->  RST
GPIO18 SCK     ---->  SCK
GPIO23 MOSI    ---->  MOSI
GPIO19 MISO    ---->  MISO
3V3            ---->  3.3V   (JANGAN 5V - RC522 hanya 3.3V)
GND            ---->  GND
GPIO21 SDA     -------------------->  SDA
GPIO22 SCL     -------------------->  SCL
5V (VIN)       -------------------->  VCC
GND            -------------------->  GND
GPIO13 ---[330Ω]--- LED merah   (anoda/kathoda sesuai RGB_COMMON_ANODE)
GPIO14 ---[330Ω]--- LED hijau
GPIO12 ---[transistor]--- Buzzer
```

Catatan penting:

- **RC522 hanya 3.3 V.** Pemberian 5 V merusak modul.
- **GPIO12 adalah pin strapping (MTDI).** Jangan sampai tertarik HIGH
  saat boot. Bila memakai buzzer aktif dua kaki (aktif-HIGH), tambahkan
  resistor pull-down atau pindahkan `PIN_BUZZER` ke GPIO 25/26.
- LED RGB **wajib** melalui resistor (220–330 Ω per kanal). Jangan
  menyambung LED langsung ke GPIO ESP32.
- LCD backpack PCF8574 umumnya 5 V. Cek apakah modulnya punya
  level shifter untuk SDA/SCL; bila tidak, gunakan modul yang aman untuk 3.3 V.
- Kanal biru LED RGB tidak dipakai firmware ini.

Detail lengkap ada di [`docs/WIRING.md`](docs/WIRING.md).

---

## 3. Struktur project

```
firmware_esp32/
├── platformio.ini              # Board ESP32, library pins, build flags
├── include/config.h            # ★ Pin, polaritas, timeout, path API
├── src/
│   ├── main.cpp                # Wiring driver → App (tidak ada logika bisnis)
│   ├── core/                   # Logika murni, tidak tahu Arduino
│   │   ├── api.h / api.cpp     # Kontrak REST + parsing JSON
│   │   ├── api_client.*        # Request builder + jam server
│   │   ├── http_client.h       # Abstraksi transport
│   │   ├── settings.*          # Model konfigurasi
│   │   ├── rfid.h, display.h, status_led.h, buzzer.h, wifi.h
│   │   ├── platform_services.h # RNG, restart, chip id, SNTP
│   │   ├── time_util.*, url.*, log.*
│   │   └── rfid.cpp
│   ├── app/                    # State machine & manager
│   │   ├── app.h / app.cpp     # ★ 12 state utama
│   │   ├── attendance_manager.*# UID → keputusan server, retry idempoten
│   │   ├── network_supervisor.*# Definisi "online" = kontak server
│   │   ├── display_manager.*   # Layout LCD 20x4
│   │   ├── led_manager.*       # Pola merah/hijau
│   │   └── buzzer_manager.*    # ★ Tabel pola bunyi
│   ├── drivers/                # Implementasi hardware ESP32
│   │   ├── lcd_i2c_display.*
│   │   ├── rfid_mfrc522.*
│   │   ├── status_led_esp32.*
│   │   └── buzzer_output_esp32.*
│   ├── platform/esp32/         # OS/driver ESP32
│   │   ├── wifi_esp32.*
│   │   ├── settings_store_nvs.*
│   │   ├── http_client_esp32.* # HTTPS + pinning CA
│   │   ├── platform_esp32.*    # RNG, restart, SNTP
│   │   └── provisioning_server_esp32.*  # Portal AP
│   └── certs/root_ca.cpp       # Root CA tertanam (ISRG Root X1)
├── docs/
│   ├── API_CONTRACT.md         # Kontrak endpoint device
│   ├── WIRING.md               # Skema & catatan hardware
│   ├── TESTING.md              # Prosedur uji + hasil uji host
│   ├── TLS.md                  # Kebijakan sertifikat
│   ├── COMPLIANCE.md           # Matriks spesifikasi → kode & test
│   └── TROUBLESHOOTING.md
├── test/
│   ├── host/                   # Tes perilaku di PC (tanpa hardware)
│   │   ├── run_host_tests.sh
│   │   ├── sim/                # Server & periferal simulasi
│   │   └── tests/              # 58 test case
│   └── platform_check/         # Type check layer ESP32
└── tools/
    ├── pem_to_cpp.py           # Ganti root CA
    ├── fetch_test_deps.sh      # Unduh ArduinoJson untuk tes host
    └── pio_size_report.py      # Ringkasan ukuran firmware
```

★ = file yang paling sering disesuaikan.

---

## 4. Instalasi & upload (PlatformIO + Python)

### 4.1 Prasyarat

- Python 3.8+ dan `pip`
- Kabel USB data (bukan kabel charge-only)
- Driver USB-UART (CP210x / CH340) sesuai board

### 4.2 Install PlatformIO

```bash
pip install -U platformio
pio --version
```

### 4.3 Build

```bash
cd firmware_esp32
pio run                    # build untuk env esp32dev
```

Build pertama mengunduh paket platform & library (butuh internet,
± 200 MB). Ukuran firmware dicetak otomatis di akhir build.

### 4.4 Flash & monitor

```bash
# Flash firmware
pio run -t upload

# Lihat log (115200 baud)
pio device monitor
```

Bila board tidak terdeteksi:

```bash
pio device list            # cek port, mis. /dev/ttyUSB0
pio run -t upload --upload-port /dev/ttyUSB0
```

Di Windows port berupa `COM3`, `COM4`, dst. Bila upload gagal dengan
"Failed to connect": tahan tombol **BOOT** di board saat proses upload
dimulai, lepaskan setelah "Connecting...".

### 4.5 Board lain

Edit `platformio.ini`, ganti baris `board`:

```ini
board = esp32-s3-devkitc-1     ; ESP32-S3
; board = esp32-c3-devkitm-1   ; ESP32-C3
; board = esp32doit-devkit-v1  ; DOIT DevKit v1
```

Perhatikan pin I2C/SPI kartu board — sesuaikan `include/config.h`.

---

## 5. Konfigurasi perangkat (mode AP)

Saat pertama kali dinyalakan, atau bila konfigurasi belum lengkap,
perangkat membuka hotspot:

1. LCD menampilkan:
   ```
   MODE KONFIGURASI
   Presensiku-1A2B
   http://192.168.4.1
   Pass: xxxxxxxx
   ```
2. Sambungkan HP/laptop ke Wi-Fi `Presensiku-XXXX` dengan password yang
   tampil di LCD (WPA2, dibuat acak per perangkat).
3. Buka `http://192.168.4.1` (biasanya otomatis terbuka karena captive
   portal).
4. Isi **SSID**, **Password Wi-Fi**, **URL Server** (wajib `https://`),
   **Device ID**, dan **Device Token** dari admin.
5. Tekan **Simpan & Verifikasi**. Perangkat mencoba Wi-Fi lalu health
   check ke server.
   - Berhasil → konfigurasi disimpan di NVS, perangkat masuk standby.
   - Gagal → konfigurasi lama **tidak dihapus**, halaman menampilkan
     alasan kegagalan.

Halaman konfigurasi hanya bisa diakses dari jaringan AP perangkat, dan
dibatasi lockout 1 menit setelah 5 percobaan submit yang tidak valid.

---

## 6. Konfigurasi pin & perilaku

Semua di [`include/config.h`](include/config.h):

| Simbol | Default | Keterangan |
|---|---|---|
| `SS_PIN` / `RST_PIN` | 5 / 2 | MFRC522 |
| `RFID_SPI_SCK/MISO/MOSI` | 18 / 19 / 23 | SPI eksplisit |
| `I2C_SDA_PIN` / `I2C_SCL_PIN` | 21 / 22 | LCD I2C |
| `LCD_I2C_ADDRESS` | `0x27` | Coba `0x3F` bila layar kosong |
| `LED_R_PIN` / `LED_G_PIN` | 13 / 14 | Kanal biru tak dipakai |
| `RGB_COMMON_ANODE` | `0` | Set `1` untuk common anode |
| `PIN_BUZZER` | 12 | **Pin strapping** — baca catatan di config.h |
| `BUZZER_PASSIVE` | `0` | Set `1` untuk passive buzzer |
| `BUZZER_ACTIVE_LEVEL` | `1` | Set `0` untuk active-low module |
| `HEALTH_INTERVAL_MS` | 20000 | Health check rutin |
| `HEARTBEAT_INTERVAL_MS` | 60000 | Heartbeat rutin |
| `OFFLINE_AFTER_MS` | 180000 | Batas dianggap offline |
| `RECONNECT_WINDOW_MS` | 300000 | 5 menit sebelum AP mode |
| `API_PATH_*` | `/api/v1/...` | Path endpoint |

Pola bunyi ada di `src/app/buzzer_manager.cpp` (tabel `kBootOk`,
`kRejected`, dst). Pola LED di `src/app/led_manager.cpp`.

---

## 7. Perilaku per state

| State | LED | LCD | Catatan |
|---|---|---|---|
| `BOOT` | merah blink lambat | splash + versi | ± 400 ms |
| `INIT_HARDWARE` | merah blink lambat | "Init hardware" | RC522 gagal 3× → `ERROR` |
| `CHECK_CONFIG` | merah blink lambat | "Cek konfigurasi" | Kosong → `AP_MODE` |
| `AP_MODE` | merah blink lambat | info AP + password | Portal HTTP aktif |
| `WIFI_CONNECTING` | merah blink lambat | SSID + percobaan ke-n | Timeout 20 s/percobaan |
| `SERVER_CHECK` | merah blink lambat | "Verifikasi server" | Health check |
| `STANDBY` | **hijau**, merah mati | nama, ONLINE, jam, instruksi | Polling RFID 250 ms |
| `RFID_READING` | hijau (busy) | UID kartu | Gate cek online |
| `ATTENDANCE_REQUEST` | hijau (busy) | "Memproses..." | 1 HTTP per tick |
| `ATTENDANCE_RESULT` | kilat hijau/merah | hasil + bunyi | 4 detik |
| `RECONNECT` | merah blink cepat | detail gangguan + sisa waktu | AP+STA aktif |
| `ERROR` | merah solid | judul + detail | Reboot 5 s |

---

## 8. Keamanan

- **Tidak ada secret di source code.** SSID, password Wi-Fi, Device
  Token, dan password AP disimpan di NVS (`Preferences`).
- **Token tidak pernah** ditampilkan di LCD maupun dicetak ke log.
  Satu-satunya nilai rahasia yang memang ditampilkan adalah **password
  AP**, karena orang yang memasang perangkat harus bisa memasukkannya —
  halaman konfigurasi sendiri tidak dapat diakses tanpa password itu.
- **HTTPS wajib diverifikasi.** Root CA tertanam; tidak ada jalur
  `setInsecure()` di seluruh kode. Lihat [`docs/TLS.md`](docs/TLS.md).
- Portal AP: WPA2, hanya jaringan AP, lockout setelah percobaan gagal.
- Retry transaksi memakai `transaction_id` yang sama → tidak ada
  absensi ganda.
- Tidak ada penyimpanan data absensi lokal.

---

## 9. Testing

```bash
# Tes logika di PC (server & perangkat simulasi) — 58 test case
cd firmware_esp32
./test/host/run_host_tests.sh

# Type check layer ESP32 terhadap signature Arduino-ESP32
./test/platform_check/run_platform_check.sh

# Build firmware sesungguhnya (butuh akses registry PlatformIO)
pio run
```

Prosedur uji hardware lengkap: [`docs/TESTING.md`](docs/TESTING.md).

---

## 10. Troubleshooting singkat

| Gejala | Penyebab umum | Solusi |
|---|---|---|
| LCD kosong / kotak hitam | Alamat I2C salah, kontras | Coba `0x3F`; putar potensiometer kontras |
| "RFID RC522 Tidak terdeteksi" | Wiring SPI / daya | Cek 3.3 V, MISO/MOSI tidak tertukar, SS di GPIO5 |
| Device tidak masuk standby | Health check gagal | Cek URL, Token, dan sertifikat HTTPS server |
| AP password tidak diketahui | — | Tampil di LCD saat mode konfigurasi |
| "PERANGKAT DITOLAK" | Device ID/Token salah atau nonaktif | Perbarui lewat portal AP |
| Kartu tidak terbaca | Jarak/antena | Tempelkan < 3 cm; hindari dekat logam/HP |
| Buzzer selalu berbunyi saat boot | GPIO12 strapping | Pindahkan pin atau tambah pull-down |

Lengkap: [`docs/TROUBLESHOOTING.md`](docs/TROUBLESHOOTING.md).

---

## 11. Lisensi & kontribusi

Lihat `LICENSE` di root repository. Sebelum mengubah kontrak API, baca
[`docs/API_CONTRACT.md`](docs/API_CONTRACT.md) §7.
