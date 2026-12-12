// =====================================================================
//  status_led.h - simple red/green indicator abstraction
// =====================================================================
#pragma once

#include <cstdint>

namespace psk {

class StatusLed {
 public:
  virtual ~StatusLed() = default;

  // level in [0, 255] (0 = off, 255 = full brightness).
  virtual void setRed(uint8_t level) = 0;
  virtual void setGreen(uint8_t level) = 0;
  virtual void begin() = 0;
};

// Minimal byte-level color helpers shared by implementations.
struct RgbLevel {
  uint8_t red;
  uint8_t green;
};

}  // namespace psk
