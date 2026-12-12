// =====================================================================
//  buzzer_output_esp32.cpp
// =====================================================================
#include "drivers/buzzer_output_esp32.h"

#include <Arduino.h>

#include "config.h"

namespace psk {

namespace {
// Channel 2 keeps the LED channels 0/1 free.
constexpr uint8_t kToneChannel = 2;
constexpr uint8_t kToneResolutionBits = 10;
}  // namespace

void BuzzerOutputEsp32::begin() {
#if BUZZER_PASSIVE
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcAttach(PIN_BUZZER, BUZZER_PASSIVE_FREQ_HZ, kToneResolutionBits);
#else
  ledcSetup(kToneChannel, BUZZER_PASSIVE_FREQ_HZ, kToneResolutionBits);
  ledcAttachPin(PIN_BUZZER, kToneChannel);
#endif
#else
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, BUZZER_ACTIVE_LEVEL ? LOW : HIGH);
#endif
  started_ = true;
  off();
}

void BuzzerOutputEsp32::on() {
  if (!started_) return;
#if BUZZER_PASSIVE
  const uint32_t maxDuty = (1U << kToneResolutionBits) - 1U;
  const uint32_t duty = maxDuty * BUZZER_PASSIVE_DUTY / 255U;
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(PIN_BUZZER, duty);
#else
  ledcWrite(kToneChannel, duty);
#endif
#else
  digitalWrite(PIN_BUZZER, BUZZER_ACTIVE_LEVEL ? HIGH : LOW);
#endif
}

void BuzzerOutputEsp32::off() {
  if (!started_) return;
#if BUZZER_PASSIVE
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(PIN_BUZZER, 0);
#else
  ledcWrite(kToneChannel, 0);
#endif
#else
  digitalWrite(PIN_BUZZER, BUZZER_ACTIVE_LEVEL ? LOW : HIGH);
#endif
}

}  // namespace psk
