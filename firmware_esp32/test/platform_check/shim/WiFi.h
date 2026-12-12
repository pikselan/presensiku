// =====================================================================
//  test/platform_check/shim/WiFi.h - signature-only WiFi shim
// =====================================================================
#pragma once

#include "Arduino.h"

typedef enum {
  WL_NO_SHIELD = 255,
  WL_IDLE_STATUS = 0,
  WL_NO_SSID_AVAIL = 1,
  WL_SCAN_COMPLETED = 2,
  WL_CONNECTED = 3,
  WL_CONNECT_FAILED = 4,
  WL_CONNECTION_LOST = 5,
  WL_DISCONNECTED = 6,
} wl_status_t;

typedef enum { WIFI_OFF = 0, WIFI_STA = 1, WIFI_AP = 2, WIFI_AP_STA = 3 } wifi_mode_t;

class WiFiClass {
 public:
  wifi_mode_t getMode();
  bool mode(wifi_mode_t m);
  wl_status_t status();
  bool begin(const char *ssid, const char *passphrase = nullptr);
  bool disconnect(bool wifioff = false, bool eraseap = false);
  bool setAutoReconnect(bool);
  IPAddress localIP();
  int32_t RSSI();
  bool softAP(const char *ssid, const char *passphrase = nullptr, int channel = 1,
              int ssid_hidden = 0, int max_connection = 4);
  bool softAPdisconnect(bool wifioff = false);
  IPAddress softAPIP();
  uint8_t softAPgetStationNum();
};

extern WiFiClass WiFi;
