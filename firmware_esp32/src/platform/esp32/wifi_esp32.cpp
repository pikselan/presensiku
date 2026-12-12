// =====================================================================
//  wifi_esp32.cpp
// =====================================================================
#include "platform/esp32/wifi_esp32.h"

#include <Arduino.h>

#include <cstring>

#include "config.h"
#include "core/log.h"

namespace psk {

void WifiEsp32::connectSta(const char *ssid, const char *password) {
  if (ssid == nullptr || ssid[0] == '\0') {
    lastState_ = WifiState::Failed;
    return;
  }
  // AP+STA: do NOT touch the soft AP here, so the provisioning page
  // keeps working while we try to associate.
  if (WiFi.getMode() == WIFI_AP) {
    WiFi.mode(WIFI_AP_STA);
  } else {
    WiFi.mode(WIFI_STA);
  }

  WiFi.disconnect(false, false);
  delay(10);  // allow the driver to settle; bounded and only on (re)try
  WiFi.setAutoReconnect(true);
  WiFi.begin(ssid, password);
  disconnectIssued_ = false;
  lastState_ = WifiState::Connecting;
  PSK_LOG_INFO("Wi-Fi: mencoba %s", ssid);
}

void WifiEsp32::disconnectSta() {
  WiFi.disconnect(true, false);
  disconnectIssued_ = true;
  lastState_ = WifiState::Idle;
}

WifiState WifiEsp32::staState() {
  wl_status_t st = WiFi.status();
  switch (st) {
    case WL_CONNECTED:
      lastState_ = WifiState::Connected;
      break;
    case WL_NO_SSID_AVAIL:
    case WL_CONNECT_FAILED:
    case WL_NO_SHIELD:
      lastState_ = WifiState::Failed;
      break;
    case WL_IDLE_STATUS:
      if (disconnectIssued_) lastState_ = WifiState::Idle;
      break;
    default:
      // WL_IDLE_STATUS / WL_SCAN_COMPLETED / WL_DISCONNECTED mean the
      // driver is still working on it.
      if (lastState_ != WifiState::Connected) lastState_ = WifiState::Connecting;
      break;
  }
  return lastState_;
}

NetworkInfo WifiEsp32::info() {
  NetworkInfo n{};
  n.connected = (WiFi.status() == WL_CONNECTED);
  n.rssi = n.connected ? (int32_t)WiFi.RSSI() : 0;
  strncpy(n.ip, n.connected ? WiFi.localIP().toString().c_str() : "0.0.0.0",
          sizeof(n.ip) - 1);
  n.ip[sizeof(n.ip) - 1] = '\0';
  return n;
}

bool WifiEsp32::startAp(const char *ssid, const char *password) {
  // AP+STA: an already associated STA link is preserved, so a device in
  // RECONNECT does not lose the Wi-Fi it is trying to recover.
  if (WiFi.getMode() != WIFI_AP_STA) WiFi.mode(WIFI_AP_STA);
  // WPA2-PSK when a password is supplied; otherwise open (should not be
  // reached because the app always generates an AP password).
  const bool ok = (password != nullptr && strlen(password) >= 8)
                      ? WiFi.softAP(ssid, password)
                      : WiFi.softAP(ssid);
  if (ok) {
    PSK_LOG_INFO("SoftAP aktif: %s ip=%s", ssid,
                 WiFi.softAPIP().toString().c_str());
  }
  return ok;
}

void WifiEsp32::stopAp() {
  if (WiFi.getMode() == WIFI_AP_STA) {
    WiFi.softAPdisconnect(false);
    WiFi.mode(WIFI_STA);
  }
}

bool WifiEsp32::apActive() {
  const wifi_mode_t mode = WiFi.getMode();
  return mode == WIFI_AP || mode == WIFI_AP_STA;
}

int WifiEsp32::clientCount() { return WiFi.softAPgetStationNum(); }

}  // namespace psk
