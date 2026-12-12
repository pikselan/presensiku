// =====================================================================
//  platform_esp32.h - RNG, restart, chip id, SNTP clock
// =====================================================================
#pragma once

#include "core/platform_services.h"

namespace psk {

class PlatformEsp32 : public PlatformServices {
 public:
  uint32_t random32() override;
  void restartDevice() override;
  uint16_t chipId16() override;
  bool clockReady() override;
  void ensureClockSynced() override;

  // Polled from loop(): applies the SNTP result to the system clock.
  void serviceClock();

 private:
  bool sntpStarted_ = false;
  uint32_t sntpStartedAt_ = 0;
};

}  // namespace psk
