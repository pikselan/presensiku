// =====================================================================
//  config.h - Pinout & board configuration (single source of truth)
// =====================================================================
//  Semua pin dan opsi level-board ada di file ini agar mudah
//  disesuaikan dengan board ESP32 yang dipakai.
//
//  Referensi wiring (sesuai skema):
//    MFRC522  : SDA/SS -> GPIO5, RST -> GPIO2, SCK -> GPIO18,
//               MOSI -> GPIO23, MISO -> GPIO19, 3V3, GND
//    LCD 20x4 : I2C, SDA -> GPIO21, SCL -> GPIO22, VCC 5V, GND
//    Buzzer   : GPIO12 (aktif/pasif - lihat BUZZER_ACTIVE_LEVEL)
//    LED RGB  : R -> GPIO13, G -> GPIO14 (kanal biru tidak dipakai)
//
//  PENTING soal GPIO12 (buzzer):
//  GPIO12 adalah pin strapping MTDI. Jika ditarik HIGH saat boot,
//  flash voltage berubah ke 1.8V dan board bisa gagal boot. Semua
//  buzzer aktif (transistor low-side atau active-low module) pada
//  pin ini perlu dipastikan tidak mengambang HIGH saat reset. Jika
//  ragu, pindahkan PIN_BUZZER ke GPIO yang bukan strapping (mis. 25/26).
// =====================================================================
#pragma once

#include <cstdint>

// ---------------------------------------------------------------------
//  Identitas firmware
// ---------------------------------------------------------------------
#define FW_NAME "presensiku-esp32"
#define FW_VERSION "1.0.0"

// ---------------------------------------------------------------------
//  PINOUT
// ---------------------------------------------------------------------
#define SS_PIN 5             // MFRC522 SDA/SS
#define RST_PIN 2            // MFRC522 RST
#define PIN_BUZZER 12        // Buzzer (aktif/pasif) - lihat catatan GPIO12
#define LED_R_PIN 13         // LED RGB kanal merah
#define LED_G_PIN 14         // LED RGB kanal hijau
// Kanal biru LED RGB tidak digunakan pada firmware ini.

// I2C LCD 20x4 (alamat 0x27). Pin I2C dapat berbeda per board.
#define I2C_SDA_PIN 21       // default ESP32 DevKit
#define I2C_SCL_PIN 22       // default ESP32 DevKit
#ifndef LCD_I2C_ADDRESS
#define LCD_I2C_ADDRESS 0x27
#endif
#define LCD_COLS 20
#define LCD_ROWS 4

// SPI MFRC522. Menggunakan VSPI default (SCK 18, MISO 19, MOSI 23)
// agar cocok dengan skema wiring. Samakan bila board kustom.
#define RFID_SPI_SCK 18
#define RFID_SPI_MISO 19
#define RFID_SPI_MOSI 23

// ---------------------------------------------------------------------
//  Polaritas hardware (mudah disesuaikan)
// ---------------------------------------------------------------------
// LED RGB: set ke 1 untuk common-anode (active-LOW), 0 untuk common-cathode.
// Wajib pakai resistor seri (mis. 220-330 ohm per kanal). GPIO ESP32
// tidak boleh menggerakkan LED tanpa resistor.
#ifndef RGB_COMMON_ANODE
#define RGB_COMMON_ANODE 0
#endif

// Buzzer: set 0 untuk active buzzer (cukup HIGH/LOW), 1 untuk passive
// buzzer yang perlu sinyal PWM/ton. Untuk passive, timer LEDC dipakai.
#ifndef BUZZER_PASSIVE
#define BUZZER_PASSIVE 0
#endif
// Level yang membunyikan buzzer. Active buzzer module umumnya aktif-LOW,
// active buzzer dua kaki umumnya aktif-HIGH. Sesuaikan saat wiring.
#ifndef BUZZER_ACTIVE_LEVEL
#define BUZZER_ACTIVE_LEVEL 1
#endif
#ifndef BUZZER_PASSIVE_FREQ_HZ
#define BUZZER_PASSIVE_FREQ_HZ 2300
#endif
// Volume/duty untuk passive buzzer (0..255). 128 ~ 50%.
#ifndef BUZZER_PASSIVE_DUTY
#define BUZZER_PASSIVE_DUTY 128
#endif

// ---------------------------------------------------------------------
//  Timeouts, interval, dan batas operasional
// ---------------------------------------------------------------------
// Jaringan & server (non-blocking, berbasis millis()).
#define WIFI_CONNECT_TIMEOUT_MS 20000      // coba konek Wi-Fi per percobaan
#define SERVER_HTTP_TIMEOUT_MS 8000        // timeout request HTTP
#define HEALTH_INTERVAL_MS 20000           // health check rutin
#define HEARTBEAT_INTERVAL_MS 60000        // heartbeat rutin
#define OFFLINE_AFTER_MS 180000            // dianggap offline > 180 dtk tanpa komunikasi sukses
#define RECONNECT_WINDOW_MS 300000         // mode AP+STA maksimal 5 menit
// Setelah 5 menit gagal, perangkat masuk AP mode, tetapi tetap
// mencoba Wi-Fi lama secara berkala:
#define AP_RETRY_INTERVAL_MS 180000        // coba lagi tiap 3 menit di AP mode

// API
#define API_PATH_HEALTH "/api/v1/device/health"
#define API_PATH_HEARTBEAT "/api/v1/device/heartbeat"
#define API_PATH_SCAN "/api/v1/attendance/scan"

// RFID
#define RFID_READ_INTERVAL_MS 250          // jeda polling minimum antar-read
#define RFID_COOLDOWN_MS 3000              // abaikan kartu sama yang masih menempel
#define RFID_UID_MAX_LEN 10

// Pola tampilan & bunyi
#define RESULT_DISPLAY_MS 4000             // lama hasil absensi ditampilkan
#define SCAN_DEDUPE_STORE 8                // jumlah UID terakhir untuk dedupe

// Konfigurasi AP
#define AP_SSID_PREFIX "Presensiku-"
#define AP_AUTH_MAX_ATTEMPTS 5
#define AP_AUTH_LOCKOUT_MS 60000

// Task scheduling
#define TICK_INTERVAL_MS 10

// NVS namespace. Token & password disimpan di sini, BUKAN di source.
#define NVS_NAMESPACE "presensiku"
#define NVS_KEY_SSID "ssid"
#define NVS_KEY_PASSWORD "pass"
#define NVS_KEY_SERVER_URL "url"
#define NVS_KEY_DEVICE_ID "dev_id"
#define NVS_KEY_DEVICE_TOKEN "dev_tok"
#define NVS_KEY_AP_PASSWORD "ap_pass"
