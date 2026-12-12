// =====================================================================
//  led_manager.h - red/green LED patterns driven by millis()
// =====================================================================
//  Spec table:
//    Booting / init        : red slow blink
//    Wi-Fi connecting      : red slow blink
//    Config AP mode        : red slow blink
//    Standby (server ok)   : red off, green on
//    Wi-Fi/server trouble  : red fast blink
//    Reconnecting          : red fast blink
//    Attendance in flight  : keep current status, both channels
//  Attendance feedback overrides briefly (green = ok, red = rejected).
// =====================================================================
#pragma once

#include <cstdint>

#include "core/status_led.h"

namespace psk {

enum class LedMode : uint8_t {
  Boot,         // red slow blink
  Connecting,   // red slow blink
  ConfigAp,     // red slow blink
  Online,       // green solid
  Offline,      // red fast blink
  Busy,         // keep last steady state (attendance in flight)
  SuccessFlash, // green solid briefly
  ErrorFlash,   // red solid briefly
};

class LedManager {
 public:
  explicit LedManager(StatusLed &led) : led_(led) {}

  void begin(uint32_t nowMs);
  // Request a mode. Re-requesting the same mode is a no-op.
  void setMode(LedMode mode, uint32_t nowMs);
  // Temporary override (success/rejection feedback).
  void flash(LedMode mode, uint32_t durationMs, uint32_t nowMs);
  void update(uint32_t nowMs);

  LedMode mode() const { return mode_; }
  bool redOn() const { return redLevel_ > 0; }
  bool greenOn() const { return greenLevel_ > 0; }
  uint8_t redLevel() const { return redLevel_; }
  uint8_t greenLevel() const { return greenLevel_; }

  // Pattern timing (exposed for tests).
  static constexpr uint32_t kSlowBlinkMs = 1000;
  static constexpr uint32_t kFastBlinkMs = 200;

 private:
  uint8_t blinkPhase(uint32_t nowMs, uint32_t periodMs, uint32_t sinceMs) const;
  void apply(uint8_t red, uint8_t green);

  StatusLed &led_;
  LedMode mode_ = LedMode::Boot;
  LedMode overrideMode_ = LedMode::Boot;
  bool overrideActive_ = false;
  uint32_t overrideUntil_ = 0;
  uint32_t modeSince_ = 0;
  uint32_t blinkSince_ = 0;
  bool blinkOn_ = false;
  uint8_t redLevel_ = 0;
  uint8_t greenLevel_ = 0;
};

}  // namespace psk
