// =====================================================================
//  buzzer_output_esp32.h - active or passive buzzer driver
// =====================================================================
//  ACTIVE buzzer  : on() drives the pin to the active level.
//  PASSIVE buzzer : on() starts a PWM tone (LEDC channel 2), off() stops
//                   it. Frequency and duty come from config.h.
//
//  The generic BuzzerManager owns all timing, so swapping the buzzer
//  type never changes the pattern rhythm.
// =====================================================================
#pragma once

#include "core/buzzer.h"

namespace psk {

class BuzzerOutputEsp32 : public BuzzerOutput {
 public:
  void begin() override;
  void on() override;
  void off() override;

 private:
  bool started_ = false;
};

}  // namespace psk
