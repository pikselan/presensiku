// =====================================================================
//  display_manager.h - LCD 20x4 screen layouts
// =====================================================================
//  Every screen is produced by writing the four lines and letting the
//  Display implementation skip unchanged lines. The panel is never
//  cleared wholesale between screens, which avoids flicker and extra
//  I2C traffic.
//
//  SECURITY: never pass the device token (or Wi-Fi password) into any
//  of these functions. They are display helpers only.
// =====================================================================
#pragma once

#include <cstdint>

#include "core/api.h"
#include "core/display.h"

namespace psk {

enum class Screen : uint8_t {
  Boot,
  WifiConnecting,
  ConfigAp,
  Standby,
  Reading,
  Sending,
  Result,
  ConnectionTrouble,
  DeviceInvalid,
  FatalError,
};

class DisplayManager {
 public:
  explicit DisplayManager(Display &display) : display_(display) {}

  bool begin();

  // ---- screens ----
  void showBoot(const char *stage);
  void showWifiConnecting(const char *ssid, uint32_t attempt);
  void showConfigAp(const char *apSsid, const char *ip,
                    const char *apPassword);
  void showStandby(const char *deviceName, const char *timeText,
                   bool serverOnline);
  void showSending(const char *uidHex);
  void showResult(const ScanResult &result);
  void showConnectionTrouble(const char *detail, uint32_t attempt,
                             uint32_t remainingSec);
  void showDeviceInvalid(const char *message);
  void showFatalError(const char *title, const char *detail);

  // Result screens return to standby after this long.
  static constexpr uint32_t kResultDurationMs = 4000;

  // Push buffered changes to the panel. Called once per loop tick.
  void flush();

  Screen screen() const { return screen_; }

 private:
  void setScreen(Screen screen);
  void line(uint8_t row, const char *fmt, ...);

  Display &display_;
  Screen screen_ = Screen::Boot;
  bool dirty_ = false;
};

}  // namespace psk
