// =====================================================================
//  test/platform_check/shim/SPI.h - signature-only shim
// =====================================================================
#pragma once

#include "Arduino.h"

class SPIClass {
 public:
  void begin(int8_t sck, int8_t miso, int8_t mosi, int8_t ss);
  void begin();
  void end();
  void beginTransaction();
  void endTransaction();
};

extern SPIClass SPI;
