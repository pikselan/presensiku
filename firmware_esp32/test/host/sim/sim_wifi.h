// =====================================================================
//  sim_wifi.h - scripted Wi-Fi for host tests
// =====================================================================
#pragma once

#include <cstring>

#include "config.h"
#include "core/wifi.h"

namespace psk {
namespace sim {

class FakeWifi : public Wifi {
 public:
  // Connection behaviour.
  bool reachable = true;         // AP exists and accepts credentials
  // Association "duration" in milliseconds. Real ESP32 association takes
  // ~1-5 s; the default here is short so tests stay fast. A value larger
  // than the app's connect timeout exercises the timeout path.
  uint32_t connectDelayMs = 500;
  uint32_t connectStartedAtMs = 0;
  char expectedSsid[33] = {};
  bool requireKnownSsid = false;

  bool apOn = false;
  int apClients = 0;

  void connectSta(const char *ssid, const char *password) override {
    (void)password;
    state = WifiState::Connecting;
    connectStartedAtMs = millisNow;
    attemptStartMs = millisNow;
    strncpy(pendingSsid, ssid ? ssid : "", sizeof(pendingSsid) - 1);
    lastSsid = std::string(pendingSsid);
  }

  void disconnectSta() override { state = WifiState::Idle; }

  WifiState staState() override {
    // Test hook: mimics `millisNow` advancing only via the harness, but
    // lets instrumentation call staState() out of band without side
    // effects during debugging.
    if (state == WifiState::Connecting) {
      if ((uint32_t)(millisNow - connectStartedAtMs) >= connectDelayMs) {
        const bool ssidOk =
            !requireKnownSsid || lastSsid == std::string(expectedSsid);
        state = (reachable && ssidOk) ? WifiState::Connected : WifiState::Failed;
      }
      // Mirror the real driver: an association attempt that never
      // succeeds becomes a failure after the timeout window instead of
      // reporting "connecting" forever.
      if (state == WifiState::Connecting && connectTimeoutMs > 0 &&
          (uint32_t)(millisNow - attemptStartMs) >= connectTimeoutMs) {
        state = WifiState::Failed;
      }
    }
    return state;
  }

  NetworkInfo info() override {
    NetworkInfo n{};
    n.connected = (staState() == WifiState::Connected);
    strcpy(n.ip, n.connected ? "203.0.113.10" : "0.0.0.0");
    n.rssi = n.connected ? -57 : 0;
    return n;
  }

  bool startAp(const char *ssid, const char *password) override {
    (void)ssid;
    (void)password;
    apOn = true;
    // Real hardware switches to WIFI_AP_STA: the STA association is
    // preserved while the soft AP serves the portal.
    return true;
  }
  void stopAp() override {
    apOn = false;
    apClients = 0;
  }
  bool apActive() override { return apOn; }
  int clientCount() override { return apClients; }

  void dropLink() {
    state = WifiState::Failed;
    reachable = false;
  }
  void restoreLink() { reachable = true; }

  WifiState state = WifiState::Idle;
  uint32_t connectTimeoutMs = WIFI_CONNECT_TIMEOUT_MS;
  uint32_t millisNow = 0;      // set by the harness each tick
  uint32_t attemptStartMs = 0;
  char pendingSsid[33] = {};
  std::string lastSsid;
};

}  // namespace sim
}  // namespace psk
