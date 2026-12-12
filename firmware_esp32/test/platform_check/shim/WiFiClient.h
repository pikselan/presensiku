// =====================================================================
//  test/platform_check/shim/WiFiClient.h
// =====================================================================
#pragma once

#include "Arduino.h"

class WiFiClient {
 public:
  bool connect(const char *host, uint16_t port);
  bool connected();
  int available();
  int readBytes(uint8_t *buffer, size_t length);
  int readBytes(char *buffer, size_t length);
  void stop();
};
