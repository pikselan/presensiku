// =====================================================================
//  main.cpp - ESP32 entry point
// =====================================================================
//  This file ONLY wires hardware drivers into the platform-independent
//  App (src/app). All behaviour lives in the tested core.
// =====================================================================
#include <Arduino.h>
#include <esp_task_wdt.h>

#include "app/app.h"
#include "app/attendance_manager.h"
#include "app/buzzer_manager.h"
#include "app/display_manager.h"
#include "app/led_manager.h"
#include "config.h"
#include "core/api_client.h"
#include "core/log.h"
#include "drivers/buzzer_output_esp32.h"
#include "drivers/lcd_i2c_display.h"
#include "drivers/rfid_mfrc522.h"
#include "drivers/status_led_esp32.h"
#include "platform/esp32/http_client_esp32.h"
#include "platform/esp32/platform_esp32.h"
#include "platform/esp32/provisioning_server_esp32.h"
#include "platform/esp32/settings_store_nvs.h"
#include "platform/esp32/wifi_esp32.h"

using namespace psk;

// ---------------------------------------------------------------------
//  Hardware drivers (static storage: no heap churn, no fragmentation)
// ---------------------------------------------------------------------
namespace {
LcdI2cDisplay g_displayHw;
StatusLedEsp32 g_ledHw;
BuzzerOutputEsp32 g_buzzerHw;
RfidMfrc522 g_rfidHw;
WifiEsp32 g_wifi;
SettingsStoreNvs g_store;
ProvisioningServerEsp32 g_portal;
HttpClientEsp32 g_http;
PlatformEsp32 g_platform;

DisplayManager g_display(g_displayHw);
LedManager g_led(g_ledHw);
BuzzerManager g_buzzer(g_buzzerHw);

// RAM shared between the API client and the state machine.
Settings g_settings;

// Response buffer for HTTP. 1 KB is plenty for the documented contract
// and keeps pressure off the ESP32 heap.
char g_httpBuffer[1024];

ApiClient g_api(g_http, g_settings, g_httpBuffer, sizeof(g_httpBuffer));
AttendanceManager g_attendance(g_api);

App g_app({g_wifi,         g_store,   g_settings, g_rfidHw,
           g_display,      g_led,     g_buzzer,   g_api,
           g_attendance,   g_portal,  g_platform});

// ---------------------------------------------------------------------
//  Logging: single sink to Serial, with secrets never passed in.
// ---------------------------------------------------------------------
void serialLogSink(LogLevel, const char *line) { Serial.println(line); }

// ---------------------------------------------------------------------
//  Watchdog: the main loop must kick it; a hang triggers a reset.
// ---------------------------------------------------------------------
constexpr uint32_t kLoopDelayMs = TICK_INTERVAL_MS;
constexpr uint32_t kWatchdogTimeoutSec = 30;
}  // namespace

void setup() {
  Serial.begin(115200);
  delay(200);  // USB serial settles; bounded once at boot
  Serial.println();
  Serial.printf("=== %s v%s ===\n", FW_NAME, FW_VERSION);

  logSetSink(serialLogSink);
#if DEBUG_LOG
  logSetMinLevel(LogLevel::Debug);
#else
  logSetMinLevel(LogLevel::Info);
#endif

  // Task watchdog also covers loop(); a wedged HTTP call or driver will
  // reboot the device instead of freezing attendance forever.
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  esp_task_wdt_config_t wdtConfig = {};
  wdtConfig.timeout_ms = kWatchdogTimeoutSec * 1000;
  wdtConfig.idle_core_mask = 0;
  wdtConfig.trigger_panic = true;
  esp_task_wdt_init(&wdtConfig);
#else
  esp_task_wdt_init(kWatchdogTimeoutSec, true);
#endif
  esp_task_wdt_add(nullptr);

  g_app.begin(millis());
}

void loop() {
  const uint32_t now = millis();

  // Clock housekeeping (SNTP result pickup) - cheap, non-blocking.
  g_platform.serviceClock();

  g_app.tick(now);

  esp_task_wdt_reset();
  delay(kLoopDelayMs);
}
