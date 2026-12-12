# Troubleshooting

## 1. Build & upload

### `pio: command not found`

```bash
pip install -U platformio
# bila "externally managed environment" (Debian/Ubuntu baru):
python3 -m venv ~/.venv-pio && source ~/.venv-pio/bin/activate && pip install -U platformio
```

### Build gagal: `Failed to connect to api.registry.platformio.org`

Registry PlatformIO tidak dapat diakses dari jaringan Anda. Coba:

```bash
pio platform install espressif32@6.9.0 --with-package=framework-arduinoespressif32
```

atau jalankan build di mesin dengan akses internet penuh / VPN.

### `Failed to connect to ESP32: Timed out waiting for packet header`

1. Pastikan kabel **data**, bukan charge-only.
2. Tahan tombol **BOOT** saat "Connecting..." muncul.
3. Turunkan kecepatan: `upload_speed = 115200` di `platformio.ini`.
4. Cek driver CP210x/CH340 terpasang (`pio device list`).

### `Sketch too big`

`platformio.ini` memakai partisi `min_spiffs.csv` (1.9 MB app). Jika
masih melebihi, set ulang `board_build.partitions = default.csv` atau
kurangi `DEBUG_LOG`.

---

## 2. LCD

| Gejala | Penyebab | Solusi |
|---|---|---|
| Layar kosong, backlight nyala | Kontras | Putar potensiometer di backpack |
| Kotak hitam semua | Inisialisasi gagal | Cek wiring SDA/SCL, alamat I2C |
| Alamat I2C salah | Modul `0x3F` | `-DLCD_I2C_ADDRESS=0x3F` |
| Karakter acak | I2C tidak stabil | Kabel lebih pendek, tambah pull-up 4.7 kΩ |
| Baris terpotong | Teks > 20 kolom | Sudah dibatasi di `display_manager.cpp` |
| Tampilan bergaris-garis | Brownout | Adaptor lebih kuat, tambah kapasitor |

Cek alamat I2C dengan sketch I2C scanner, atau ubah sementara dan coba
`0x27`/`0x3F`.

---

## 3. RFID (MFRC522)

| Gejala | Penyebab | Solusi |
|---|---|---|
| "RFID RC522 Tidak terdeteksi" | SPI/CS salah | Cek SS=GPIO5, RST=GPIO2 |
| Idem | Daya | RC522 **wajib 3.3 V** |
| Idem | MISO/MOSI tertukar | Tukar GPIO19/GPIO23 |
| Kartu tidak terbaca padahal init OK | Jarak | < 3 cm, hindari logam |
| Kartu terbaca lalu tidak lagi | False latch | Perangkat membuka kunci setelah transaksi; pastikan kartu diangkat > 0,5 cm |
| Scan ganda pada satu tap | Latch dilepas terlalu cepat | Kartu yang sama diblokir 3 detik (`RFID_COOLDOWN_MS`) |
| UID terbalik | Konvensi arah | Firmware memakai urutan dari RC522; backend harus konsisten |

---

## 4. Buzzer

| Gejala | Penyebab | Solusi |
|---|---|---|
| Berbunyi terus sejak boot | GPIO12 strapping tertarik HIGH | Pindah ke GPIO25/26, tambah pull-down 10 kΩ, atau pakai transistor low-side |
| Tidak berbunyi (active) | Polaritas | Ubah `BUZZER_ACTIVE_LEVEL` |
| Berbunyi sangat lemah | Pasif dengan tegangan rendah | Set `BUZZER_PASSIVE=1` dan sesuaikan `BUZZER_PASSIVE_DUTY` |
| Bunyi terputus-putus | Gangguan daya | Pisahkan jalur daya buzzer, tambah kapasitor |
| Buzzer mengganggu scan | Beban daya | Gunakan transistor, jangan tarik langsung dari GPIO |

---

## 5. LED RGB

| Gejala | Penyebab | Solusi |
|---|---|---|
| Terbalik (hijau/mеrah) | Polaritas | Ubah `RGB_COMMON_ANODE` |
| Tidak menyala | Resistor terlalu besar / wiring | Cek dengan multimeter |
| Sangat redup | Resistor 1 kΩ+ | Gunakan 220–330 Ω |
| Selalu menyala | Common anode salah | Set `1` untuk common anode |

---

## 6. Wi-Fi & server

| Gejala | Penyebab | Solusi |
|---|---|---|
| Tidak pernah standby | Health check gagal | Cek URL via browser dari HP di jaringan yang sama |
| "PERANGKAT DITOLAK" | Token salah / nonaktif | Perbaiki lewat portal AP |
| Health gagal saat HTTPS | Jam belum sinkron | Tunggu 10–30 s; cek NTP tidak diblokir |
| Health gagal khusus HTTPS | Root CA tidak cocok | Ganti `root_ca.cpp` dengan CA server Anda |
| Reconnect terus | Wi-Fi lemah | Lihat kekuatan sinyal (diag RSSI), dekatkan ke AP |
| Server memakai HTTP | Konfigurasi | Peringatan muncul di log; gunakan HTTPS |
| `401` pada semua request | Header/body tidak cocok | Bandingkan dengan `docs/API_CONTRACT.md` |
| `404` pada endpoint | Backend belum menyediakan | Implementasikan 3 endpoint device |

### Memeriksa dari luar

```bash
# Dari HP yang terhubung ke jaringan perangkat, bukan AP-nya
curl -si https://api.contoh.id/api/v1/device/health \
  -H 'Content-Type: application/json' \
  -H 'X-Device-Id: DEV-01' \
  -H 'X-Device-Token: TOKEN' \
  -d '{"device_id":"DEV-01","device_token":"TOKEN"}'
```

Harus mengembalikan `{"success":true,...}`. Jika tidak, masalah ada di
backend, bukan firmware.

---

## 7. Mode konfigurasi AP

| Gejala | Penyebab | Solusi |
|---|---|---|
| Hotspot tidak muncul | NVS punya config valid | Putuskan Wi-Fi server atau hapus NVS |
| Halaman tidak terbuka | Captive portal tidak terpicu | Buka manual 192.168.4.1 |
| "Terlalu banyak percobaan" | Lockout 1 menit | Tunggu, lalu coba lagi |
| Password AP lupa | — | Tampil di LCD mode AP |
| "Gagal verifikasi" | Wi-Fi/URL/token salah | Baca pesan di halaman, konfigurasi lama tetap aman |

### Menghapus konfigurasi (factory reset manual)

Tambahkan sementara di `setup()` sebelum `g_app.begin()`:

```cpp
g_store.erase();  // hapus kredensial NVS
```

Lalu flash, boot sekali, dan hapus baris tersebut. Atau flash proyek lain
yang memanggil `Preferences` `clear()`.

---

## 8. Perilaku state machine

| Gejala | Arti |
|---|---|
| Berkedip merah cepat terus | RECONNECT — server tidak terjangkau |
| LED merah solid | ERROR — reboot otomatis 5 s |
| "Sisa Xs ke AP mode" | Hitung mundur 5 menit sebelum AP fallback |
| Perangkat reboot berulang | Brownout atau watchdog; cek adaptor dan log |
| Tetap standby saat server mati | Normal untuk < 180 s; heartbeat berikutnya akan mendeteksi |

---

## 9. Log serial yang aman dibagikan

Saat melaporkan masalah, sertakan log serial 115200 baud, tetapi
**jangan pernah menyertakan**:

- Device Token
- Password Wi-Fi
- Password AP

Firmware tidak mencetak nilai tersebut. Jika Anda menambahkan log
debug sendiri, sensor terlebih dahulu.

---

## 10. Mencari masalah parsing JSON

Aktifkan log debug sementara:

```ini
; platformio.ini
build_flags = ${env.build_flags} -DDEBUG_LOG=1
```

Log akan menampilkan status HTTP dan panjang body (bukan isi body,
supaya token tidak bocor). Untuk inspeksi body penuh, sementara ubah
`api.cpp` dan **jangan** deploy build tersebut.
