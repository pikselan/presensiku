// =====================================================================
//  wifi.h - Wi-Fi link + soft-AP abstraction
// =====================================================================
#pragma once

#include <cstddef>
#include <cstdint>

namespace psk {

enum class WifiState : uint8_t { Idle, Connecting, Connected, Failed };

struct NetworkInfo {
  bool connected;
  char ip[16];      // "192.168.1.50" or "0.0.0.0"
  int32_t rssi;     // dBm
};

class Wifi {
 public:
  virtual ~Wifi() = default;

  // STA mode only, begin a connection attempt. Non-blocking.
  virtual void connectSta(const char *ssid, const char *password) = 0;
  virtual void disconnectSta() = 0;
  virtual WifiState staState() = 0;
  virtual NetworkInfo info() = 0;

  // Soft AP for provisioning. May run concurrently with STA (AP+STA).
  virtual bool startAp(const char *ssid, const char *password) = 0;
  virtual void stopAp() = 0;
  virtual bool apActive() = 0;
  virtual int clientCount() = 0;
};

}  // namespace psk
