// =====================================================================
//  platform_services.h - tiny platform surface needed by the core
// =====================================================================
//  Keeping these behind an interface keeps `app/` pure C++ (host
//  testable) while the ESP32 build provides real implementations.
// =====================================================================
#pragma once

#include <cstddef>
#include <cstdint>

namespace psk {

class PlatformServices {
 public:
  virtual ~PlatformServices() = default;

  // Hardware/software random 32-bit value (used for AP password and
  // transaction id seed). Must not return a constant.
  virtual uint32_t random32() = 0;

  // Graceful-ish restart of the MCU.
  virtual void restartDevice() = 0;

  // Low 16 bits of the chip id, used to build a unique AP SSID.
  virtual uint16_t chipId16() = 0;

  // True when the system clock is good enough for TLS certificate
  // validation. On the ESP32 this is SNTP; the host always returns true.
  virtual bool clockReady() = 0;

  // Attempt clock synchronisation (no-op when already ready).
  virtual void ensureClockSynced() = 0;
};

}  // namespace psk
