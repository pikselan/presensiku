// =====================================================================
//  status_led_esp32.h - red/green channels of an RGB LED
// =====================================================================
//  Common-anode vs common-cathode is handled by inverting the duty in
//  software (see RGB_COMMON_ANODE in config.h). The blue channel is
//  intentionally not wired up in this firmware.
//
//  ledcWrite() uses 8-bit resolution, so brightness ramps are possible
//  later without touching the pattern logic.
// =====================================================================
#pragma once

#include "core/status_led.h"

namespace psk {

class StatusLedEsp32 : public StatusLed {
 public:
  void begin() override;
  void setRed(uint8_t level) override;
  void setGreen(uint8_t level) override;

 private:
  void write(uint8_t pin, uint8_t channel, uint8_t level);
  bool started_ = false;
};

}  // namespace psk
