// =====================================================================
//  test/platform_check/shim/HTTPClient.h - signature-only shim
// =====================================================================
#pragma once

#include "Arduino.h"
#include "WiFi.h"
#include "WiFiClient.h"
#include "WiFiClientSecure.h"

#define HTTPC_ERROR_READ_TIMEOUT (-11)

class Client;

class HTTPClient {
 public:
  HTTPClient();
  ~HTTPClient();
  bool begin(const String &url);
  bool begin(WiFiClient &client, const String &url);
  bool begin(WiFiClientSecure &client, const String &url);
  void end();
  void setReuse(bool reuse);
  void setConnectTimeout(int32_t timeout);
  void setTimeout(uint16_t timeout);
  void addHeader(const String &name, const String &value, bool first = false,
                 bool replace = true);
  int POST(uint8_t *payload, size_t size);
  int POST(const String &payload);
  int getSize();
  WiFiClient *getStreamPtr();
  bool connected();
};

// Introduced in Arduino-ESP32 3.x; declared unconditionally so the 3.x
// code path is type-checked. The 2.x #if branch is exercised too because
// ESP_ARDUINO_VERSION_MAJOR can be overridden on the command line.
class NetworkClient;
