// =====================================================================
//  sim_peripherals.h - fake LCD, LED, buzzer, RFID, settings, portal
// =====================================================================
#pragma once

#include <cstring>
#include <string>
#include <vector>

#include "app/display_manager.h"
#include "app/led_manager.h"
#include "app/network_supervisor.h"
#include "core/buzzer.h"
#include "core/display.h"
#include "core/platform_services.h"
#include "core/rfid.h"
#include "core/settings.h"
#include "core/status_led.h"
#include "app/app.h"

namespace psk {
namespace sim {

// ---------------------------------------------------------------------
//  Display: keeps a 4x20 text framebuffer, counts physical writes.
// ---------------------------------------------------------------------
class FakeDisplay : public Display {
 public:
  bool begin() override {
    begun = true;
    return beginOk;
  }

  void setLine(uint8_t row, const char *text) override {
    if (row >= 4) return;
    std::string value = text ? text : "";
    if (value.size() > 20) value.resize(20);
    while (value.size() < 20) value.push_back(' ');
    pending[row] = value;
  }

  void invalidate() override {
    for (auto &line : written) line.clear();
  }

  void commit() override {
    for (int i = 0; i < 4; ++i) {
      if (pending[i] != written[i]) {
        written[i] = pending[i];
        writes++;
        history.push_back(pending[i]);
      }
    }
  }

  std::string row(int i) const { return written[i]; }
  std::string screen() const {
    std::string s;
    for (int i = 0; i < 4; ++i) {
      s += written[i];
      if (i < 3) s += "\n";
    }
    return s;
  }
  bool contains(const std::string &needle) const {
    return screen().find(needle) != std::string::npos;
  }

  bool beginOk = true;
  bool begun = false;
  int writes = 0;
  std::string pending[4];
  std::string written[4];
  std::vector<std::string> history;
};

// ---------------------------------------------------------------------
//  LED: records channel levels.
// ---------------------------------------------------------------------
class FakeLed : public StatusLed {
 public:
  void begin() override {}
  void setRed(uint8_t level) override {
    red = level;
    if (level > 0) redOnEvents++;
  }
  void setGreen(uint8_t level) override { green = level; }

  uint8_t red = 0;
  uint8_t green = 0;
  int redOnEvents = 0;
};

// ---------------------------------------------------------------------
//  Buzzer: counts on/off transitions to validate patterns.
// ---------------------------------------------------------------------
class FakeBuzzer : public BuzzerOutput {
 public:
  void begin() override {}
  void on() override {
    if (!state) beeps++;
    state = true;
  }
  void off() override { state = false; }

  bool state = false;
  int beeps = 0;
};

// ---------------------------------------------------------------------
//  RFID: a scripted queue of cards + presence semantics.
// ---------------------------------------------------------------------
class FakeRfid : public RfidReader {
 public:
  bool begin() override { return initOk; }

  bool pollUid(uint32_t nowMs, Uid &out) override {
    if (!present) {
      // A card placed while a previous one is being consumed.
      if (queue.empty()) return false;
      current = queue.front();
      queue.erase(queue.begin());
      present = true;
      presentSince = nowMs;
      cardRemovedSince = 0;
      out = current;
      return true;
    }
    // Same card still on the reader: suppress like the real driver.
    return false;
  }

  void releaseCard() override {
    present = false;
    if (cardRemovedSince == 0) cardRemovedSince = 1;
  }

  void presentCard(const Uid &uid) { queue.push_back(uid); }
  void removeCard() { present = false; }

  bool initOk = true;
  bool present = false;
  Uid current{};
  uint32_t presentSince = 0;
  uint32_t cardRemovedSince = 0;
  std::vector<Uid> queue;
};

// ---------------------------------------------------------------------
//  Settings: in-memory NVS replacement.
// ---------------------------------------------------------------------
class FakeSettingsStore : public SettingsStore {
 public:
  bool load(Settings &out) override {
    if (!hasRecord) return false;
    out = settings;
    return true;
  }
  bool save(const Settings &in) override {
    settings = in;
    hasRecord = true;
    saves++;
    return true;
  }
  bool exists() override { return hasRecord; }
  void erase() override {
    settings = Settings();
    hasRecord = false;
  }

  Settings settings;
  bool hasRecord = false;
  int saves = 0;
};

// ---------------------------------------------------------------------
//  Provisioning portal: scriptable submission.
// ---------------------------------------------------------------------
class FakeProvisioning : public ProvisioningServer {
 public:
  bool begin(const char *apSsid, const char *apPassword) override {
    (void)apPassword;
    started = true;
    ssid = apSsid ? apSsid : "";
    return beginOk;
  }
  void end() override { started = false; }
  bool active() const override { return started; }
  void handle() override { handles++; }
  bool takePendingSubmission(Settings &out) override {
    if (!hasPending) return false;
    hasPending = false;
    out = pending;
    return true;
  }
  void setVerificationResult(bool ok, const char *message) override {
    lastOk = ok;
    lastMessage = message ? message : "";
    results++;
  }
  bool lockedOut() const override { return false; }
  const char *apIp() const override { return "192.168.4.1"; }

  void submit(const Settings &s) {
    pending = s;
    hasPending = true;
  }

  bool beginOk = true;
  bool started = false;
  int handles = 0;
  int results = 0;
  bool lastOk = false;
  std::string lastMessage;
  std::string ssid;
  bool hasPending = false;
  Settings pending;
};

// ---------------------------------------------------------------------
//  Platform services: deterministic randomness + restart counter.
// ---------------------------------------------------------------------
class FakePlatform : public PlatformServices {
 public:
  uint32_t random32() override {
    randomState = randomState * 1664525u + 1013904223u;
    randomCalls++;
    return randomState;
  }
  void restartDevice() override { restarts++; }
  uint16_t chipId16() override { return 0x1A2B; }
  bool clockReady() override { return clockIsReady; }
  void ensureClockSynced() override {
    syncCalls++;
    clockIsReady = true;
  }

  uint32_t randomState = 12345;
  int randomCalls = 0;
  int restarts = 0;
  int syncCalls = 0;
  bool clockIsReady = false;
};

}  // namespace sim
}  // namespace psk
