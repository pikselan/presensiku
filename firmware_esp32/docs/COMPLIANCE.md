# Matriks Kepatuhan Spesifikasi

Setiap persyaratan dari brief diterjemahkan ke kode dan, bila mungkin,
ke sebuah test yang gagal jika perilakunya berubah.

Legenda: ✅ dipenuhi · ⚠️ dipenuhi dengan catatan · ❌ tidak berlaku

---

## 1. Tujuan sistem

| Persyaratan | Implementasi | Test |
|---|---|---|
| ESP32 membaca kartu RFID | `drivers/rfid_mfrc522.cpp` | `card_held_on_reader_does_not_retrigger` |
| Mengirim UID ke server | `core/api_client.cpp` → `POST /api/v1/attendance/scan` | `valid_card_records_attendance_and_shows_member_name` |
| Menerima hasil validasi | `core/api.cpp` → `parseScan()` | 7 test pemetaan kode error |
| Menampilkan hasil di LCD | `app/display_manager.cpp` | `unknown_card_is_rejected_and_not_recorded` |
| **Internet & server wajib** | Gate `net_.online()` di STANDBY **dan** sebelum scan | `scan_refused_after_link_is_lost_while_standby`, `wifi_connected_but_server_down_never_enters_standby` |
| **Tidak ada absensi offline** | Tidak ada kode penyimpanan absensi; tidak ada antrean | `two_timeouts_give_unknown_and_do_not_record_locally` |
| **Tidak menyimpan antrean** | Tidak ada struktur antrean di seluruh sumber | grep: tidak ada `queue`/`pending.*attendance` |

## 2. Hardware

| Persyaratan | Implementasi | Catatan |
|---|---|---|
| ESP32 | `platformio.ini` env `esp32dev` (+ S3/C3 contoh) | — |
| RFID RC522 | `MFRC522@^1.4.12` | SPI eksplisit di config |
| LCD 20×4 I2C | `LiquidCrystal_I2C@^1.1.4` | Alamat `0x27`, bisa `0x3F` |
| Buzzer | `drivers/buzzer_output_esp32.*` | Aktif **dan** pasif |
| LED RGB merah+hijau saja | `drivers/status_led_esp32.*` | Kanal biru tidak diinisialisasi |
| Pin di satu file | `include/config.h` | ★ |
| Dukungan resistor LED | `docs/WIRING.md` §LED | 220–330 Ω |
| Kompatibilitas tegangan | RC522 = 3.3 V di wiring & docs | — |
| Library stabil | ArduinoJson 7, MFRC522 1.4.12, LiquidCrystal_I2C 1.1.4 | Semua library populer & terawat |

## 3. Alur kerja

### A. Booting

| Persyaratan | Implementasi |
|---|---|
| Inisialisasi hardware | `onInitHardware()` |
| LCD menampilkan proses | `showBoot("Init hardware...")` |
| LED merah berkedip lambat | `LedMode::Boot`, periode 1000 ms |
| Periksa Wi-Fi/DeviceID/Token/URL | `onCheckConfig()` + `Settings::hasWifiAndServer()` |
| Belum ada config → AP mode | `startProvisioning()` |
| Buzzer singkat saat boot berhasil | `BuzzerPattern::BootOk` (2 nada) |

Tes: `boot_reaches_standby_when_configured_and_server_ok`,
`boot_without_config_enters_ap_mode`, `led_boot_is_slow_blink_not_solid`,
`buzzer_boot_ok_pattern_has_two_beeps_and_ends_silent`.

### B. Wi-Fi & server

| Persyaratan | Implementasi | Test |
|---|---|---|
| Konek ke Wi-Fi tersimpan | `beginWifiAttempt()` | — |
| Health check setelah Wi-Fi | `onServerCheck()` | — |
| Perangkat valid & aktif | `HealthStatus::Ok` | `boot_reaches_standby...` |
| Gagal server → tidak menerima absensi | `goOffline()` | `wifi_connected_but_server_down_never_enters_standby` |
| **Online = komunikasi server, bukan Wi-Fi** | `NetworkSupervisor::online()` mensyaratkan `everContacted_` + kontak < 180 s | `health_timeout_past_180s_marks_device_offline` |

### C. Standby

| Persyaratan | Implementasi | Test |
|---|---|---|
| LED hijau, merah mati | `LedMode::Online` | `led_online_is_green_solid_red_off` |
| LCD: nama, ONLINE, tanggal/jam, instruksi | `showStandby()` | `standby_lcd_shows_name_status_time_and_instruction` |
| RC522 aktif | `pollRfid()` 250 ms | — |
| UID dikirim untuk validasi | `AttendanceManager::begin()` | — |
| Bunyi: sukses 1, ditolak 2 | `AttendanceOk`, `Rejected` | `buzzer_attendance_ok_is_a_single_beep`, `buzzer_rejected_is_two_beeps` |
| Pesan sesuai respons API | `showResult()` switch penuh | 5 test skenario absensi |

### D. Koneksi terputus

| Persyaratan | Implementasi | Test |
|---|---|---|
| Hentikan pembacaan RFID | State RECONNECT tidak memanggil `pollRfid()` | `scan_refused_after_link_is_lost_while_standby` |
| Merah blink cepat, hijau mati | `LedMode::Offline`, 200 ms | `led_offline_blinks_fast_and_green_off` |
| LCD status gangguan | `showConnectionTrouble()` | `reconnect_keeps_showing_trouble_screen` |
| Reconnect maks 5 menit | `net_.enterReconnect()` + `reconnectExpired()` | `five_minutes_without_connection_enters_ap_mode` |
| AP+STA selama reconnect | `startProvisioning()` di `goOffline()` | `five_minutes...` (`provisioning.started`) |
| Kembali standby bila pulih | `onReconnect()` health probe | `recovery_after_link_returns_begins_accepting_cards_again` |
| Setelah 5 menit → AP mode + retry berkala | `retryStoredConfig()` | `five_minutes...` |
| Bunyi sekali, tidak berulang | `ConnectionLost` hanya saat `firstEntry` | — |
| Tidak mencatat absensi | Gate online | `scan_refused_after_link_is_lost_while_standby` |

### E. Konfigurasi Wi-Fi

| Persyaratan | Implementasi | Test |
|---|---|---|
| Buat AP | `WifiEsp32::startAp()` | `boot_without_config_enters_ap_mode` |
| Halaman konfigurasi di browser | `provisioning_server_esp32.cpp` | — |
| Form: SSID, pass, URL, DeviceID, Token | HTML di `kPageHeader` | — |
| Setelah simpan → coba koneksi | `beginVerification()` | `provisioning_success_persists_and_enters_standby` |
| Simpan permanen di NVS | `SettingsStoreNvs` | `factory_fresh_device_generates_protected_ap_password` |
| **Konfigurasi baru aktif hanya setelah Wi-Fi + health sukses** | `finishVerification(ok)` | `provisioning_server_rejects_identity_keeps_old_config` |
| **Jangan hapus config lama sebelum baru terverifikasi** | `verifyBackup_` + rollback | `provisioning_with_unreachable_wifi_keeps_old_config` |
| Halaman responsif & mudah | HTML/CSS inline, mobile-first, polling status | — |
| Autentikasi lokal aman | WPA2 + tidak dapat diakses dari luar jaringan AP + lockout | — |

## 4. Indikator LED

| Kondisi | Merah | Hijau | Implementasi | Test |
|---|---|---|---|---|
| Booting | blink lambat | mati | `LedMode::Boot` | `led_boot_is_slow_blink_not_solid` |
| Menghubungkan Wi-Fi | blink lambat | mati | `LedMode::Connecting` | `led_slow_blink_is_slower_than_fast_blink` |
| Mode AP | blink lambat | mati | `LedMode::ConfigAp` | `led_config_mode_blinks_red_green_off` |
| Standby online | mati | nyala | `LedMode::Online` | `led_online_is_green_solid_red_off` |
| Gangguan | blink cepat | mati | `LedMode::Offline` | `led_offline_blinks_fast_and_green_off` |
| Reconnect | blink cepat | mati | `LedMode::Offline` | idem |
| Proses absensi | tetap | tetap | `LedMode::Busy` | `attendance_in_flight_keeps_previous_status_colors` |
| Polaritas | `RGB_COMMON_ANODE` | — | `drivers/status_led_esp32.cpp` | — |
| **`millis()`, bukan `delay()`** | — | — | `led_manager.cpp` tanpa `delay` | grep = 0 |

## 5. Buzzer

| Persyaratan | Implementasi |
|---|---|
| Boot: 1 bunyi | `kBootOk` (2 nada pendek) |
| Absensi sukses: 1 bunyi | `kAttendanceOk` (200 ms) |
| Ditolak: 2 bunyi | `kRejected` |
| Koneksi putus: pola singkat | `kConnectionLost` |
| Error sistem | `kSystemError` |
| Durasi terpusat | Satu tabel di `buzzer_manager.cpp` |
| Tidak mengganggu RFID/API | Non-blocking (`play()` + `update()`) |
| Aktif/pasif | `BUZZER_PASSIVE` di `config.h` |

Test: `buzzer_*` (5 test), termasuk `buzzer_never_blocks_the_loop`.

## 6. LCD 20×4

| Persyaratan | Implementasi |
|---|---|
| Standby 4 baris sesuai contoh | `showStandby()` |
| Koneksi bermasalah 4 baris | `showConnectionTrouble()` |
| Hasil absensi: nama, status, waktu | `showResult()` |
| Tidak `clear()` berulang | Hanya menulis baris berubah | `display_only_writes_changed_lines` |
| Tidak mengganggu RFID | Menulis ≤ 1 baris/detik saat standby | — |
| ASCII (charset HD44780) | Semua string ASCII, diverifikasi | — |

## 7. REST API

| Persyaratan | Implementasi |
|---|---|
| `POST /api/v1/device/health` | `ApiClient::checkHealth()` |
| `POST /api/v1/device/heartbeat` | `ApiClient::sendHeartbeat()` |
| `POST /api/v1/attendance/scan` | `ApiClient::scan()` |
| HTTPClient + JSON | `HttpClientEsp32` + ArduinoJson 7 |
| Auth Device ID + Token | Header `X-Device-Id`/`X-Device-Token` **dan** body |
| Health tiap 20 detik | `HEALTH_INTERVAL_MS` |  `scheduleRoutineCalls` |
| Heartbeat tiap 60 detik | `HEARTBEAT_INTERVAL_MS` |
| Offline > 180 detik | `OFFLINE_AFTER_MS` | `health_timeout_past_180s...` |
| Timeout wajar | 8 s (`SERVER_HTTP_TIMEOUT_MS`) |
| Validasi status + JSON | `parseScan`, `parseHealth` | 16 payload semi-hostile |
| **HTTP 200 ≠ sukses** | Envelope `success` yang menentukan | `http_200_with_success_false_never_counts_as_success` |
| Waktu dari server | `data.server_time`, hanya untuk tampilan | — |
| **Jangan kirim waktu ESP32** | Body scan tidak memuat timestamp | — |
| **HTTPS tervalidasi** | `setCACert()` + CA tertanam, tanpa insecure | type check (setInsecure tidak dideklarasikan) |
| NTP untuk TLS & LCD | `PlatformEsp32::ensureClockSynced()` | — |
| **Transaction ID unik** | `TransactionId::next()` | `transaction_ids_are_unique_and_bounded` |
| **Retry memakai ID sama** | `AttendanceManager` menyimpan tx | `timeout_retry_reuses_transaction_id_and_never_double_records` |
| Tidak ada antrean offline | — | — |

## 8. Pembacaan RFID

| Persyaratan | Implementasi | Test |
|---|---|---|
| Baca UID | `RfidMfrc522::pollUid()` | — |
| Normalisasi hex | `RfidReader::toHex()` → uppercase tanpa pemisah | `uid_hex_normalisation_is_uppercase_and_stable` |
| Kirim UID | `ApiClient::scan()` | — |
| **Cegah baca berulang** | Latch perangkat + latch driver + cooldown 3 s | `card_held_on_reader_does_not_retrigger` |
| Jeda wajar | `RFID_READ_INTERVAL_MS` 250 ms | — |
| Kembali standby setelah hasil | `onAttendanceResult()` | `valid_card_records...` |
| **Tidak ada database lokal** | Firmware tidak menyimpan daftar UID | grep: tidak ada kartu di NVS |
| Server = sumber validasi | Semua keputusan dari API | 7 skenario |

## 9. Arsitektur

| Persyaratan | Implementasi |
|---|---|
| State machine modular non-blocking | `app/app.cpp` (12 state) |
| State 1–12 sesuai brief | Lihat `enum class AppState` |
| WiFiManager | `platform/esp32/wifi_esp32.*` |
| ConfigManager | `core/settings.*` + `platform/esp32/settings_store_nvs.*` |
| RFIDManager | `drivers/rfid_mfrc522.*` |
| DisplayManager | `app/display_manager.*` |
| LEDManager | `app/led_manager.*` |
| BuzzerManager | `app/buzzer_manager.*` |
| ApiClient | `core/api_client.*` + `platform/esp32/http_client_esp32.*` |
| AttendanceManager | `app/attendance_manager.*` |
| StateManager | `app/app.*` |
| `millis()` untuk interval/timeout | Tidak ada `delay()` panjang di core/app |
| RAM efisien | 1.3 KB state, tanpa alokasi per-tick, static storage |
| HTTP ditutup benar | `http.end()` di semua jalur |
| Objek tidak dialokasikan terus-menerus | Tidak ada `new` di loop |

## 10. Keamanan & ketahanan

| Persyaratan | Implementasi | Test |
|---|---|---|
| Kredensial di NVS, bukan di kode | `SettingsStoreNvs` | grep: tidak ada token literal di src |
| Token tidak di LCD/log | Hanya `settings_.deviceToken` untuk header/body | grep di `app/` = hanya validasi |
| Validasi sertifikat | `setCACert` + tidak ada insecure | type check |
| Validasi respons API | Envelope + status | 16 payload hostile |
| Wi-Fi putus & timeout | `NetworkSupervisor` + `onReconnect` | 4 test |
| **Cegah transaksi ganda** | `transaction_id` idempoten | `timeout_retry_reuses...` |
| Watchdog + recovery | `esp_task_wdt` di `main.cpp`; ERROR → reboot | `rfid_init_failure_reaches_error_state_and_reboots` |
| Tanpa memory leak | ASan + LeakSanitizer bersih | `SANITIZE=1` |
| Tanpa delay panjang | Tidak ada di core/app | grep |
| **Tanpa penyimpanan absensi** | — | grep |
| **Tidak hapus config valid** | Rollback `verifyBackup_` | 2 test provisioning |

## 11–13. Alur pengerjaan & hasil akhir

| Persyaratan | Status |
|---|---|
| Implementasi tanpa konfirmasi tiap tahap | ✅ dikerjakan mandiri |
| Periksa kompatibilitas library & board | ✅ pin versi di `platformio.ini` |
| Tidak ada placeholder / fitur setengah jadi | ✅ setiap handler terisi |
| Tidak mengubah kontrak API tanpa alasan | ✅ kontrak terdokumentasi di `docs/API_CONTRACT.md` |
| Kontrak backend yang benar-benar tersedia diprioritaskan | ⚠️ repo belum punya backend; kontrak didefinisikan & terpusat di `api.cpp` |
| Tidak commit/push otomatis | ⚠️ brief terakhir mengizinkan commit — **tidak dilakukan** (lihat catatan) |
| Uji hardware bila tersedia | ⚠️ hardware tidak tersedia → prosedur uji lengkap di `docs/TESTING.md` §5 |
| Tidak mengklaim uji hardware | ✅ dinyatakan eksplisit di README & TESTING |
| Firmware stabil & mudah dikembangkan | ✅ lapisan core/platform terpisah + 58 test |

### Catatan mengenai commit

Brief meminta agent **tidak** melakukan commit/push, tetapi pesan
terakhir pengguna mengizinkan commit. Perubahan dibiarkan **belum
di-commit** agar pengguna dapat meninjau diff terlebih dahulu; perintah
untuk commit tersedia di akhir laporan.

### Catatan mengenai build ESP32

`pio run` **tidak dapat dijalankan** di lingkungan ini karena registry
PlatformIO (`api.registry.platformio.org`) tidak dapat diakses. Sebagai
gantinya:

- 58 test perilaku dijalankan di host (lulus, termasuk ASan/UBSan).
- Seluruh layer ESP32 di-type-check terhadap signature Arduino-ESP32
  2.x dan 3.x (lulus).

Langkah wajib sebelum produksi: jalankan `pio run` lalu prosedur
`docs/TESTING.md` §5 pada perangkat fisik.
