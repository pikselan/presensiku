// =====================================================================
//  http_client_esp32.h - HTTPS/HTTP POST with certificate validation
// =====================================================================
//  Uses the ESP32 core's HTTPClient on top of WiFiClientSecure.
//
//  Certificate policy (see docs/TLS.md):
//   * The backend's root CA is embedded (include/certs/root_ca.h) and
//     pinned with setCACert(). Verification is NEVER disabled: there is
//     no setInsecure() path in this firmware.
//   * If the configured URL is plain http:// the request is clearly
//     logged as insecure once per boot, because device tokens must not
//     travel in clear text over the internet. Use HTTPS in production.
// =====================================================================
#pragma once

#include <HTTPClient.h>
#include <WiFiClient.h>
#include <WiFiClientSecure.h>

#include "core/http_client.h"

namespace psk {

class HttpClientEsp32 : public HttpClient {
 public:
  HttpClientEsp32() : secure_(nullptr) {}
  ~HttpClientEsp32() override;

  TransportResult post(const HttpRequest &req, HttpResponse &resp) override;
  uint32_t nowMs() override;

 private:
  // One client instance reused across requests; created lazily and
  // destroyed after every request to release the TLS session buffers.
  WiFiClientSecure *secure_;
  bool warnedInsecure_ = false;
};

}  // namespace psk
