# Panduan & Hasil Pengujian

Dokumen ini menjelaskan **apa yang sudah diuji**, **apa yang belum**, dan
**prosedur uji hardware** yang harus dijalankan sebelum perangkat dipakai.

---

## 1. Ringkasan status pengujian

| Lapisan | Metode | Status |
|---|---|---|
| Logika state machine, API, LED, buzzer, LCD layout, provisioning | 58 test case di PC dengan server & periferal simulasi | ✅ **Lulus** (58/58) |
| Parsing JSON & pemetaan kode error | Termasuk dalam test di atas | ✅ Lulus |
| Type check layer ESP32 (driver, NVS, HTTPS, portal) | `g++ -fsyntax-only` terhadap shim signature Arduino-ESP32 2.x & 3.x | ✅ Lulus |
| Memory safety (buffer overrun, leak, UB) | Seluruh 58 test dijalankan ulang dengan ASan + UBSan + LeakSanitizer | ✅ **Bersih** |
| Build firmware ESP32 (Xtensa, PlatformIO) | `pio run` | ⚠️ **Belum dijalankan** – registry PlatformIO tidak dapat diakses dari lingkungan build ini |
| Flash ke hardware & uji fisik (RFID, LCD, LED, buzzer, Wi-Fi) | Pengujian manual | ⚠️ **Belum dilakukan** – hardware tidak tersedia |

> **Tidak ada klaim pengujian hardware dalam dokumen ini.** Semua hasil
> di bawah berasal dari build host (logika) dan type check (API), bukan
> dari perangkat fisik.

---

## 2. Menjalankan tes host

```bash
cd firmware_esp32
./test/host/run_host_tests.sh           # ringkas
./test/host/run_host_tests.sh --verbose # tampilkan setiap assertion
```

Prasyarat: `g++` (C++17), `bash`, dan akses ke github.com pada run
pertama. Header ArduinoJson 7 (kode pihak ketiga) **tidak** disimpan di
repository; skrip test mengunduhnya otomatis ke
`test/host/vendor/` (di-ignore git) lewat `tools/fetch_test_deps.sh`.

Tanpa jaringan, sediakan salinan ArduinoJson yang sudah ada:

```bash
ARDUINOJSON_SRC=/path/ke/ArduinoJson/src ./tools/fetch_test_deps.sh
```

Output yang diharapkan:

```
58 test case(s), 0 check failure(s)
```

### Cakupan test

| File | Yang diuji |
|---|---|
| `test_boot_standby.cpp` | Urutan boot, standby hanya setelah health OK, LCD standby, AP mode pada perangkat baru, password AP acak tersimpan, kegagalan RC522 → ERROR + reboot, LED blink lambat |
| `test_attendance.cpp` | Absensi sukses, kartu tak dikenal, anggota nonaktif, absen ganda, kartu menempel tidak memicu ulang, retry idempoten pada timeout, 2× timeout → hasil "tidak diketahui" tanpa pencatatan, HTTP 500 bukan sukses, HTTP 200 + `success:false` bukan sukses, penolakan scan saat link putus, pemulihan, AP mode setelah 5 menit, offline setelah 180 detik |
| `test_provisioning.cpp` | Konfigurasi baru disimpan hanya setelah terverifikasi, token salah tidak menimpa konfigurasi lama, Wi-Fi tak terjangkau tidak menimpa konfigurasi lama, URL tidak valid ditolak, tampilan LCD AP |
| `test_indicators.cpp` | Jumlah bunyi per pola, pola koneksi putus berbeda dari penolakan, buzzer non-blocking, LED solid/blink/override, LCD hanya menulis baris berubah, batas 20 kolom, **13 layar hasil semuanya pas 20×4 tanpa kata terpotong**, layar gangguan + countdown |
| `test_time_util.cpp` | Timer `millis()` + rollover, format tanggal/jam, tahun > 2038, parsing JSON semi-hostile (16 payload), kode error → status, validasi URL, normalisasi UID, keunikan 10.000 transaction id |

### Menguji ulang satu perilaku

Tambahkan `TEST_CASE(...)` baru di `test/host/tests/` — semua file
`test_*.cpp` otomatis dikompilasi. Simulator server ada di
`test/host/sim/sim_server.h` (bisa mengatur timeout, 500, kartu, dan
menghitung duplikasi `transaction_id`).

---

## 3. Type check platform layer

```bash
./test/platform_check/run_platform_check.sh
```

Memeriksa `src/main.cpp`, `src/drivers/*`, dan `src/platform/esp32/*`
terhadap shim bertanda tangan Arduino-ESP32. Bermanfaat untuk menangkap
salah nama fungsi/API saat driver diperbarui.

Batasan: **tidak** mendeteksi link error, penggunaan memori, atau
masalah khusus Xtensa. Tetap jalankan `pio run`.

---

## 4. Build firmware sesungguhnya

```bash
cd firmware_esp32
pio run
```

Build pertama butuh internet. Bila berhasil, ukuran firmware tercetak.
Laporkan error build (jika ada) beserta versi PlatformIO
(`pio --version`).

---

## 5. Prosedur pengujian hardware (wajib sebelum produksi)

Siapkan: 1 ESP32 DevKit, RC522, LCD 20×4 I2C, buzzer, LED RGB (R/G),
2 kabel micro USB data, kartu RFID minimal 2 (satu terdaftar, satu tidak),
akses ke backend.

### 5.1 Self test hardware (tanpa Wi-Fi)

| # | Langkah | Hasil yang diharapkan |
|---|---|---|
| 1 | Flash firmware, buka serial monitor 115200 | Banner `presensiku-esp32 v1.0.0` |
| 2 | Amati LCD | Splash → "Cek konfigurasi" → "MODE KONFIGURASI" |
| 3 | Amati LED | Merah berkedip **lambat** (±1 s) |
| 4 | Uji dengan config kosong | AP `Presensiku-XXXX` muncul di daftar Wi-Fi HP |
| 5 | Cek LCD | SSID, `http://192.168.4.1`, password AP tampil |
| 6 | Sambung ke AP, buka 192.168.4.1 | Form konfigurasi tampil responsif |

**Gagal jika:** buzzer berbunyi terus saat boot (masalah strapping GPIO12),
LCD kotak hitam (kontras/alamat I2C), atau RC522 tidak terdeteksi.

### 5.2 Konfigurasi & verifikasi

| # | Langkah | Hasil yang diharapkan |
|---|---|---|
| 7 | Isi SSID, password Wi-Fi sekolah, URL `https://...`, Device ID & Token valid → Simpan | Halaman menampilkan "Memverifikasi..." lalu "Berhasil" |
| 8 | Amati LCD | Masuk standby: nama perangkat, **ONLINE**, tanggal/jam, "Tempelkan kartu RFID" |
| 9 | Amati LED | **Hijau menyala**, merah mati |
| 10 | Cek backend | Perangkat tercatat online (health + heartbeat diterima) |
| 11 | Amati serial | `heartbeat` tiap ±60 s, tanpa token di log |

**Gagal jika:** token muncul di log, LCD menampilkan token, atau
perangkat standby padahal server menolak.

### 5.3 Absensi

| # | Skenario | Hasil |
|---|---|---|
| 12 | Tempelkan kartu **terdaftar** | LCD: "ABSENSI BERHASIL" + nama anggota + jam (dari server); Buzzer **satu** bunyi; LED kilat hijau; kembali standby 4 s |
| 13 | Cek backend | Tepat **satu** record absensi, waktu sesuai server (bukan jam ESP32) |
| 14 | Tahan kartu yang sama >10 s | **Tidak** ada scan kedua |
| 15 | Angkat lalu tempel lagi | "SUDAH ABSEN" + dua bunyi (aturan backend) |
| 16 | Tempelkan kartu **tidak terdaftar** | "KARTU TIDAK DIKENAL", dua bunyi, tidak ada record baru |
| 17 | Tempelkan kartu anggota **nonaktif** | "ANGGOTA TIDAK AKTIF", dua bunyi |
| 18 | Cek backend | Tidak ada absensi tercatat untuk #16 & #17 |

### 5.4 Gangguan koneksi

| # | Langkah | Hasil |
|---|---|---|
| 19 | Matikan VPS (server) | Dalam ±20–40 s: LCD "STATUS KONEKSI", LED merah **berkedip cepat**, hijau mati, **satu** pola bunyi peringatan (tidak berulang) |
| 20 | Tempelkan kartu saat gangguan | Ditolak — **tidak ada** request scan, tidak ada antrean |
| 21 | Nyalakan VPS kembali | Perangkat reconnect sendiri ≤ 5 menit → standby, hijau menyala |
| 22 | Matikan Wi-Fi (cabut AP) selama >5 menit | Masuk mode AP (`Presensiku-XXXX`) tetapi tetap mencoba Wi-Fi lama berkala; nyalakan Wi-Fi → kembali standby otomatis |
| 23 | Selama reconnect, sambung ke AP | Halaman konfigurasi tetap dapat diakses (AP+STA) |

### 5.5 Uji ketahanan

| # | Langkah | Hasil |
|---|---|---|
| 24 | Cabut-adan daya 20× saat standby | Selalu boot kembali ke standby |
| 25 | Cabut daya saat absensi berlangsung | Boot ulang normal; **tidak ada** record ganda |
| 26 | Uji "timeout lalu retry": blokir port 443 sementara saat scan (iptables di router/VPS) | Perangkat retry 1× dengan `transaction_id` sama; backend tidak membuat record ganda |
| 27 | Biarkan berjalan 24 jam | Tidak reboot spontan, heap stabil (pantau `ESP.getFreeHeap()` bila ditambahkan ke log) |
| 28 | Ganti token di backend | Perangkat kehilangan akses, tampil "PERANGKAT DITOLAK" dalam ≤ 20 s |

### 5.6 Kalibrasi perangkat keras

| # | Parameter | Cara |
|---|---|---|
| 29 | Kontras LCD | Potensiometer backpack hingga teks jelas |
| 30 | Jarak baca RFID | Tempelkan kartu pada 1/2/3 cm; catat jarak maksimum |
| 31 | Volume buzzer | Ganti nilai durasi di `buzzer_manager.cpp`; pola: `BootOk` (2 nada), `AttendanceOk` (1 bunyi), `Rejected` (2 bunyi) |
| 32 | Polaritas LED | Jika hijau nyala saat seharusnya mati, ubah `RGB_COMMON_ANODE` |

---

## 6. Catatan hasil pengujian host (log)

Pengujian dijalankan pada build host, menggunakan `g++ 12.2.0`.
Jumlah akhir 58 test case (0 kegagalan), juga bersih di bawah
AddressSanitizer + UBSan + LeakSanitizer (`SANITIZE=1`):

```
[ TEST ] valid_card_records_attendance_and_shows_member_name
[ TEST ] unknown_card_is_rejected_and_not_recorded
[ TEST ] inactive_member_is_rejected
[ TEST ] duplicate_tap_same_day_is_reported
[ TEST ] card_held_on_reader_does_not_retrigger
[ TEST ] timeout_retry_reuses_transaction_id_and_never_double_records
[ TEST ] two_timeouts_give_unknown_and_do_not_record_locally
[ TEST ] server_500_never_counts_as_success
[ TEST ] http_200_with_success_false_never_counts_as_success
[ TEST ] scan_refused_after_link_is_lost_while_standby
[ TEST ] recovery_after_link_returns_begins_accepting_cards_again
[ TEST ] five_minutes_without_connection_enters_ap_mode
[ TEST ] health_timeout_past_180s_marks_device_offline
[ TEST ] boot_reaches_standby_when_configured_and_server_ok
[ TEST ] standby_lcd_shows_name_status_time_and_instruction
[ TEST ] wifi_connected_but_server_down_never_enters_standby
[ TEST ] boot_without_config_enters_ap_mode
[ TEST ] factory_fresh_device_generates_protected_ap_password
[ TEST ] rfid_init_failure_reaches_error_state_and_reboots
[ TEST ] led_boot_is_slow_blink_not_solid
[ TEST ] buzzer_boot_ok_pattern_has_two_beeps_and_ends_silent
[ TEST ] buzzer_attendance_ok_is_a_single_beep
[ TEST ] buzzer_rejected_is_two_beeps
[ TEST ] buzzer_connection_lost_is_distinct_from_rejected
[ TEST ] buzzer_never_blocks_the_loop
[ TEST ] led_online_is_green_solid_red_off
[ TEST ] led_offline_blinks_fast_and_green_off
[ TEST ] led_slow_blink_is_slower_than_fast_blink
[ TEST ] led_success_flash_overrides_then_restores_online
[ TEST ] led_error_flash_turns_red_then_goes_back_online
[ TEST ] led_config_mode_blinks_red_green_off
[ TEST ] attendance_in_flight_keeps_previous_status_colors
[ TEST ] display_only_writes_changed_lines
[ TEST ] display_lines_never_exceed_twenty_columns
[ TEST ] every_result_screen_fits_the_panel
[ TEST ] connection_trouble_screen_fits_and_shows_countdown
[ TEST ] provisioning_success_persists_and_enters_standby
[ TEST ] provisioning_server_rejects_identity_keeps_old_config
[ TEST ] provisioning_with_unreachable_wifi_keeps_old_config
[ TEST ] provisioning_rejects_invalid_server_url
[ TEST ] ap_mode_lcd_shows_ssid_and_portal_address
[ TEST ] timer_expires_once_per_interval
[ TEST ] timer_survives_millis_rollover
[ TEST ] elapsed_helper_handles_wrap
[ TEST ] format_datetime_epoch_zero
[ TEST ] format_datetime_known_value
[ TEST ] format_datetime_leap_day
[ TEST ] format_datetime_year_2038_plus
[ TEST ] json_parsing_survives_truncated_and_hostile_input
[ TEST ] http_status_alone_cannot_forge_success
[ TEST ] error_codes_map_to_expected_statuses
[ TEST ] url_validation
[ TEST ] trim_trailing_slash
[ TEST ] uid_hex_normalisation_is_uppercase_and_stable
[ TEST ] transaction_ids_are_unique_and_bounded

========================================
58 test case(s), 0 check failure(s)
========================================
```

Type check platform layer:

```
  checking src/main.cpp
  checking src/certs/root_ca.cpp
  checking src/drivers/lcd_i2c_display.cpp
  checking src/drivers/status_led_esp32.cpp
  checking src/drivers/buzzer_output_esp32.cpp
  checking src/drivers/rfid_mfrc522.cpp
  checking src/platform/esp32/wifi_esp32.cpp
  checking src/platform/esp32/settings_store_nvs.cpp
  checking src/platform/esp32/http_client_esp32.cpp
  checking src/platform/esp32/platform_esp32.cpp
  checking src/platform/esp32/provisioning_server_esp32.cpp
  checking 2.x compatibility branches
Platform layer type check: OK
```

---

## 7. Bug yang ditemukan & diperbaiki selama pengujian

Dicatat agar tidak terulang:

1. **HTTP 403 untuk anggota nonaktif salah dibaca sebagai "perangkat tidak
   valid".** Body JSON `MEMBER_INACTIVE` kini diprioritaskan di atas HTTP
   status (`api.cpp`).
2. **Koneksi Wi-Fi putus tidak terdeteksi cepat di standby** — perangkat
   menunggu hingga 180 detik. Kini status STA diperiksa setiap tick.
3. **Mode AP hanya mencoba konfigurasi tersimpan tiap 3 menit dan
   memeriksa server sebelum Wi-Fi selesai terhubung.** Kini STA dicoba
   ulang tiap 8 detik dan health diprobe setelah asosiasi.
4. **Buzzer hanya maju satu segmen per `update()`**, sehingga pola
   terlewat jika loop tertunda. Kini berbasis batas waktu kumulatif.
5. **Verifikasi konfigurasi memblokir dengan loop sinkron** dan
   memajukan waktu palsu. Kini dipecah menjadi fase
   `Connecting` → `Health` yang non-blocking.
6. **Teks AP melebihi 20 kolom** sehingga baris LCD terpotong. Teks dan
   SSID dipersingkat.
