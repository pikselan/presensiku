// =====================================================================
//  wifi_esp32.h - STA + SoftAP over the Arduino WiFi driver
// =====================================================================
#pragma once

#include <WiFi.h>

#include "core/wifi.h"

namespace psk {

class WifiEsp32 : public Wifi {
 public:
  void connectSta(const char *ssid, const char *password) override;
  void disconnectSta() override;
  WifiState staState() override;
  NetworkInfo info() override;

  bool startAp(const char *ssid, const char *password) override;
  void stopAp() override;
  bool apActive() override;
  int clientCount() override;

  // Called from the main loop: publishes the health flag into the
  // captive-portal DNS server the provisioning layer owns.
  bool apClientPresent() { return WiFi.softAPgetStationNum() > 0; }

 private:
  WifiState lastState_ = WifiState::Idle;
  bool disconnectIssued_ = false;
};

}  // namespace psk
