// =====================================================================
//  test/platform_check/shim/WiFiClientSecure.h
// =====================================================================
#pragma once

#include "WiFiClient.h"

class WiFiClientSecure : public WiFiClient {
 public:
  void setCACert(const char *rootCA);
  void setCertificate(const char *client_ca);
  void setPrivateKey(const char *private_key);
  // NOTE: setInsecure() is deliberately NOT declared: the firmware must
  // never disable certificate validation, and this shim enforces that.
};
