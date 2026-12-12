// =====================================================================
//  platform_esp32.cpp
// =====================================================================
#include "platform/esp32/platform_esp32.h"

#include <Arduino.h>
#include <esp_random.h>
#include <esp_system.h>
#include <time.h>

#include "core/log.h"

namespace psk {

namespace {
// Any epoch after 2024-01-01 means SNTP already produced a real date.
constexpr time_t kPlausibleEpoch = 1704067200;
}  // namespace

uint32_t PlatformEsp32::random32() { return esp_random(); }

void PlatformEsp32::restartDevice() {
  PSK_LOG_WARN("Restart perangkat atas permintaan state machine");
  delay(50);  // let the log line flush
  esp_restart();
}

uint16_t PlatformEsp32::chipId16() {
  const uint64_t mac = ESP.getEfuseMac();
  return (uint16_t)(mac & 0xFFFFU);
}

bool PlatformEsp32::clockReady() {
  const time_t now = time(nullptr);
  return now >= kPlausibleEpoch;
}

void PlatformEsp32::ensureClockSynced() {
  if (sntpStarted_) return;
  // configTzTime starts SNTP in the background. UTC is used because the
  // device only needs a monotonic-ish wall clock for TLS validity; all
  // attendance timestamps come from the server.
  configTzTime("UTC0", "pool.ntp.org", "time.google.com", "id.pool.ntp.org");
  sntpStarted_ = true;
  sntpStartedAt_ = millis();
  PSK_LOG_INFO("SNTP dimulai untuk validasi sertifikat");
}

void PlatformEsp32::serviceClock() {
  (void)sntpStartedAt_;
}

}  // namespace psk
