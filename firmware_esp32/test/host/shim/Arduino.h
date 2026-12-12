// =====================================================================
//  test/host/shim/Arduino.h - minimal Arduino stand-in for host builds
// =====================================================================
//  Only used by the host test build. The real firmware compiles against
//  the Arduino-ESP32 core provided by PlatformIO.
// =====================================================================
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

// Arduino-ish string (std::string is enough for the host tests).
using String = std::string;

inline unsigned long millis() { return 0; }
inline void delay(unsigned long) {}

#ifndef PROGMEM
#define PROGMEM
#endif
#ifndef F
#define F(x) (x)
#endif

// We deliberately do NOT shim WiFi, Wire, SPI, WebServer, or
// HTTPClient here: the core never includes them. Anything that does
// will fail to compile, which keeps the layering honest.
