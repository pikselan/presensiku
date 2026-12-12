// =====================================================================
//  test/platform_check/shim/Wire.h - signature-only shim
// =====================================================================
#pragma once

#include "Arduino.h"

class TwoWire {
 public:
  bool begin(int sda, int scl, uint32_t frequency = 100000);
  void beginTransmission(uint8_t address);
  size_t write(uint8_t data);
  uint8_t endTransmission();
  uint8_t requestFrom(uint8_t address, uint8_t size);
  int read();
  int available();
};

extern TwoWire Wire;
