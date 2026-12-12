# Presensiku

Sistem presensi (absensi) berbasis kartu RFID untuk sekolah/instansi.

## Struktur

| Folder | Isi |
|---|---|
| [`firmware_esp32/`](firmware_esp32/) | Firmware perangkat ESP32 (RFID RC522, LCD 20×4, buzzer, LED, Wi-Fi, REST API) |

## Firmware ESP32

Firmware absensi RFID yang terintegrasi dengan backend di VPS:

- Membaca kartu MIFARE via MFRC522.
- Memvalidasi ke server (`/api/v1/device/health`, `/heartbeat`, `/attendance/scan`).
- Menampilkan hasil di LCD 20×4, LED merah/hijau, dan buzzer.
- Konfigurasi Wi-Fi & kredensial lewat halaman AP (captive portal).
- **Absensi hanya dicatat server** — tidak ada mode offline dan tidak ada antrean lokal.

Mulai dari [`firmware_esp32/README.md`](firmware_esp32/README.md).

### Build & uji cepat

```bash
cd firmware_esp32

# Tes logika di PC (tanpa hardware) — 56 test case
./test/host/run_host_tests.sh

# Type check layer ESP32 terhadap Arduino-ESP32 2.x/3.x
./test/platform_check/run_platform_check.sh

# Build & flash firmware ke board
pip install -U platformio
pio run -t upload
pio device monitor
```

### Dokumentasi

- [Instalasi & konfigurasi pin](firmware_esp32/README.md)
- [Kontrak REST API](firmware_esp32/docs/API_CONTRACT.md)
- [Wiring & hardware](firmware_esp32/docs/WIRING.md)
- [Panduan pengujian](firmware_esp32/docs/TESTING.md)
- [Kebijakan TLS](firmware_esp32/docs/TLS.md)
- [Troubleshooting](firmware_esp32/docs/TROUBLESHOOTING.md)
- [Matriks kepatuhan spesifikasi](firmware_esp32/docs/COMPLIANCE.md)
