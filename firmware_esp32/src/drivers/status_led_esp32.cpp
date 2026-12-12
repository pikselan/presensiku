// =====================================================================
//  status_led_esp32.cpp
// =====================================================================
#include "drivers/status_led_esp32.h"

#include <Arduino.h>

#include "config.h"

namespace psk {

namespace {
// Two independent LEDC channels (0 and 1) at 5 kHz / 8 bit.
constexpr uint8_t kRedChannel = 0;
constexpr uint8_t kGreenChannel = 1;
constexpr uint32_t kFreqHz = 5000;
constexpr uint8_t kResolutionBits = 8;
constexpr uint32_t kMaxDuty = (1U << kResolutionBits) - 1;
}  // namespace

void StatusLedEsp32::begin() {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcAttach(LED_R_PIN, kFreqHz, kResolutionBits);
  ledcAttach(LED_G_PIN, kFreqHz, kResolutionBits);
#else
  ledcSetup(kRedChannel, kFreqHz, kResolutionBits);
  ledcSetup(kGreenChannel, kFreqHz, kResolutionBits);
  ledcAttachPin(LED_R_PIN, kRedChannel);
  ledcAttachPin(LED_G_PIN, kGreenChannel);
#endif
  started_ = true;
  setRed(0);
  setGreen(0);
}

void StatusLedEsp32::write(uint8_t pin, uint8_t channel, uint8_t level) {
  uint32_t duty = (uint32_t)level * kMaxDuty / 255U;
#if RGB_COMMON_ANODE
  // Common anode: the pin sinks current, so invert the duty cycle.
  duty = kMaxDuty - duty;
#endif
  if (!started_) return;
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  (void)channel;
  ledcWrite(pin, duty);
#else
  (void)pin;
  ledcWrite(channel, duty);
#endif
}

void StatusLedEsp32::setRed(uint8_t level) {
  write(LED_R_PIN, kRedChannel, level);
}

void StatusLedEsp32::setGreen(uint8_t level) {
  write(LED_G_PIN, kGreenChannel, level);
}

}  // namespace psk
