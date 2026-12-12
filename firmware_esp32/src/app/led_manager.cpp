// =====================================================================
//  led_manager.cpp
// =====================================================================
#include "app/led_manager.h"

namespace psk {

void LedManager::begin(uint32_t nowMs) {
  led_.begin();
  modeSince_ = nowMs;
  blinkSince_ = nowMs;
  blinkOn_ = true;
  apply(0, 0);
}

void LedManager::setMode(LedMode mode, uint32_t nowMs) {
  if (mode == mode_) return;
  mode_ = mode;
  modeSince_ = nowMs;
  blinkSince_ = nowMs;
  blinkOn_ = true;
  // A new state supersedes any pending feedback flash.
  overrideActive_ = false;
}

void LedManager::flash(LedMode mode, uint32_t durationMs, uint32_t nowMs) {
  overrideMode_ = mode;
  overrideActive_ = true;
  overrideUntil_ = nowMs + durationMs;
}

void LedManager::apply(uint8_t red, uint8_t green) {
  if (red != redLevel_) {
    redLevel_ = red;
    led_.setRed(red);
  }
  if (green != greenLevel_) {
    greenLevel_ = green;
    led_.setGreen(green);
  }
}

void LedManager::update(uint32_t nowMs) {
  if (overrideActive_) {
    if ((int32_t)(nowMs - overrideUntil_) < 0) {
      if (overrideMode_ == LedMode::SuccessFlash) {
        apply(0, 255);
      } else {
        apply(255, 0);
      }
      return;
    }
    overrideActive_ = false;
  }

  switch (mode_) {
    case LedMode::Boot:
    case LedMode::Connecting:
    case LedMode::ConfigAp: {
      if ((uint32_t)(nowMs - blinkSince_) >= kSlowBlinkMs) {
        blinkSince_ = nowMs;
        blinkOn_ = !blinkOn_;
      }
      apply(blinkOn_ ? 255 : 0, 0);
      break;
    }
    case LedMode::Online:
      apply(0, 255);
      break;
    case LedMode::Offline: {
      if ((uint32_t)(nowMs - blinkSince_) >= kFastBlinkMs) {
        blinkSince_ = nowMs;
        blinkOn_ = !blinkOn_;
      }
      apply(blinkOn_ ? 255 : 0, 0);
      break;
    }
    case LedMode::Busy:
      // Preserve whatever steady state was previously shown. We do not
      // know the previous mode here, so keep the last output levels.
      break;
    case LedMode::SuccessFlash:
      apply(0, 255);
      break;
    case LedMode::ErrorFlash:
      apply(255, 0);
      break;
  }
}

}  // namespace psk
