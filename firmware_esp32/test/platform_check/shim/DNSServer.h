// =====================================================================
//  test/platform_check/shim/DNSServer.h - signature-only shim
// =====================================================================
#pragma once

#include "Arduino.h"

enum class DNSReplyCode { NoError = 0, FormErr = 1, ServFail = 2, NonExistentDomain = 3 };

class DNSServer {
 public:
  void setErrorReplyCode(DNSReplyCode code);
  bool start(uint16_t port, const char *domainName, IPAddress resolvedIP);
  void stop();
  void processNextRequest();
};
