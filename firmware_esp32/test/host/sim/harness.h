// =====================================================================
//  harness.h - assembles the app with simulated collaborators
// =====================================================================
#pragma once

#include <cstring>
#include <string>

#include "app/app.h"
#include "app/attendance_manager.h"
#include "app/buzzer_manager.h"
#include "app/display_manager.h"
#include "app/led_manager.h"
#include "core/api_client.h"
#include "sim_peripherals.h"
#include "sim_server.h"
#include "sim_wifi.h"

namespace psk {
namespace sim {

// A ready-to-run device whose clock we advance by hand.
class Device {
 public:
  Device()
      : led(ledHw),
        buzzer(buzzerHw),
        api(server, settings, scratch, sizeof(scratch)),
        attendance(api),
        app({wifi, store, settings, rfid, display, led, buzzer, api,
             attendance, provisioning, platform}) {}

  void boot(uint32_t startMs = 0) {
    TransactionId::seed(0xC0FFEE);
    TransactionId::resetForTests();
    now = startMs;
    app.begin(now);
  }

  // Advance the clock and run the loop at the firmware tick rate.
  void run(uint32_t durationMs, uint32_t tickMs = TICK_INTERVAL_MS) {
    const uint32_t end = now + durationMs;
    while ((int32_t)(end - now) > 0) {
      now += tickMs;
      tick();
    }
  }

  void tick() {
    server.clockMs = now;
    wifi.millisNow = now;
    app.tick(now);
  }

  // Advance until predicate true or timeout. Returns elapsed ms.
  template <typename Fn>
  uint32_t runUntil(Fn predicate, uint32_t timeoutMs = 60000,
                    uint32_t tickMs = TICK_INTERVAL_MS) {
    const uint32_t start = now;
    while ((uint32_t)(now - start) < timeoutMs) {
      if (predicate()) return (uint32_t)(now - start);
      now += tickMs;
      tick();
    }
    return (uint32_t)(now - start);
  }

  void presentCard(uint8_t a, uint8_t b, uint8_t c, uint8_t d) {
    Uid uid{{a, b, c, d}, 4};
    rfid.presentCard(uid);
  }
  void presentCard(const char *hex) {
    Uid uid{};
    uid.size = 0;
    for (size_t i = 0; hex[i] && hex[i + 1] && uid.size < 10; i += 2) {
      auto hexVal = [](char c) -> uint8_t {
        if (c >= '0' && c <= '9') return (uint8_t)(c - '0');
        if (c >= 'a' && c <= 'f') return (uint8_t)(c - 'a' + 10);
        if (c >= 'A' && c <= 'F') return (uint8_t)(c - 'A' + 10);
        return 0;
      };
      uid.bytes[uid.size++] = (uint8_t)((hexVal(hex[i]) << 4) | hexVal(hex[i + 1]));
    }
    rfid.presentCard(uid);
  }

  void removeCard() { rfid.removeCard(); }

  // Seed NVS with a usable configuration.
  void provision(const char *ssid = "SekolahNet",
                 const char *url = "https://api.presensiku.id",
                 const char *devId = "DEV-01",
                 const char *token = "TOKEN-ABCDEF") {
    Settings s;
    strncpy(s.ssid, ssid, sizeof(s.ssid) - 1);
    strncpy(s.password, "rahasia-wifi", sizeof(s.password) - 1);
    strncpy(s.serverUrl, url, sizeof(s.serverUrl) - 1);
    strncpy(s.deviceId, devId, sizeof(s.deviceId) - 1);
    strncpy(s.deviceToken, token, sizeof(s.deviceToken) - 1);
    strncpy(s.apPassword, "setup-1234", sizeof(s.apPassword) - 1);
    store.save(s);
  }

  // Boot + run until the app reaches STANDBY (or timeout).
  bool bootToStandby(uint32_t timeoutMs = 20000) {
    boot();
    const uint32_t started = now;
    while ((uint32_t)(now - started) < timeoutMs) {
      if (app.state() == AppState::STANDBY) return true;
      now += 10;
      tick();
    }
    return app.state() == AppState::STANDBY;
  }

  FakeServer server;
  FakeWifi wifi;
  FakeSettingsStore store;
  FakeRfid rfid;
  FakeDisplay displayHw;
  FakeLed ledHw;
  FakeBuzzer buzzerHw;
  FakeProvisioning provisioning;
  FakePlatform platform;

  Settings settings;  // live config shared by App and ApiClient
  char scratch[1024]{};

  DisplayManager display{displayHw};
  LedManager led;
  BuzzerManager buzzer;
  ApiClient api;
  AttendanceManager attendance;
  App app;

  uint32_t now = 0;
};

}  // namespace sim
}  // namespace psk
