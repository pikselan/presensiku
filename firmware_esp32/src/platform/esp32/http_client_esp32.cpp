// =====================================================================
//  http_client_esp32.cpp
// =====================================================================
#include "platform/esp32/http_client_esp32.h"

#include <Arduino.h>

#include <cstring>
#include <memory>

#include "config.h"
#include "core/log.h"
#include "core/url.h"

namespace psk {

extern const char kRootCaPem[];  // defined in certs/root_ca.cpp

HttpClientEsp32::~HttpClientEsp32() {
  if (secure_ != nullptr) {
    delete secure_;
    secure_ = nullptr;
  }
}

uint32_t HttpClientEsp32::nowMs() { return (uint32_t)millis(); }

TransportResult HttpClientEsp32::post(const HttpRequest &req,
                                      HttpResponse &resp) {
  if (req.url == nullptr || req.body == nullptr || resp.body == nullptr) {
    return TransportResult::InternalError;
  }

  const bool https = isHttpsUrl(req.url);
  HTTPClient http;
  // Reuse connections when possible; always close afterwards so the
  // ESP32 does not hold several TLS sockets open.
  http.setReuse(false);
  http.setConnectTimeout(req.timeoutMs);
  http.setTimeout(req.timeoutMs);

  std::unique_ptr<WiFiClientSecure> secure;
  bool began = false;

  if (https) {
    secure.reset(new WiFiClientSecure());
    if (kRootCaPem[0] != '\0') {
      secure->setCACert(kRootCaPem);
    } else {
      // A build without a pinned CA must fail loudly instead of quietly
      // falling back to an insecure connection.
      PSK_LOG_ERROR("HTTPS tanpa root CA tertanam - minta admin pasang CA");
      return TransportResult::TlsError;
    }
    began = http.begin(*secure, req.url);
  } else {
    if (!warnedInsecure_) {
      warnedInsecure_ = true;
      PSK_LOG_WARN("Server memakai HTTP tanpa TLS - token rawan disadap");
    }
    began = http.begin(req.url);
  }

  if (!began) {
    http.end();
    return TransportResult::ConnectFailed;
  }

  http.addHeader("Content-Type", "application/json");
  http.addHeader("Accept", "application/json");
  http.addHeader("X-Device-Id", req.deviceId != nullptr ? req.deviceId : "");
  http.addHeader("X-Device-Token",
                 req.deviceToken != nullptr ? req.deviceToken : "");

  const int status = http.POST((uint8_t *)req.body, strlen(req.body));
  if (status <= 0) {
    const TransportResult result = (status == HTTPC_ERROR_READ_TIMEOUT)
                                       ? TransportResult::Timeout
                                       : TransportResult::ConnectFailed;
    http.end();
    PSK_LOG_WARN("POST %s gagal: %d", https ? "https" : "http", status);
    return result;
  }

  resp.status = status;
  WiFiClient *stream = http.getStreamPtr();
  const int available = http.getSize();
  size_t total = 0;

  // Read the body with a hard cap; a hostile/buggy server must not be
  // able to exhaust RAM.
  const uint16_t cap = resp.capacity > 0 ? (uint16_t)(resp.capacity - 1) : 0;
  const uint32_t deadline = millis() + req.timeoutMs;

  if (available >= 0) {
    // Content-Length known.
    const size_t want = (size_t)available < cap ? (size_t)available : cap;
    while (total < want && (int32_t)(millis() - deadline) < 0) {
      const int n = stream->readBytes(resp.body + total, want - total);
      if (n <= 0) break;
      total += (size_t)n;
    }
  } else {
    // Chunked/unknown length: read until the stream idles out.
    while (total < cap && (int32_t)(millis() - deadline) < 0) {
      if (!stream->available()) {
        if (!http.connected()) break;
        delay(2);
        continue;
      }
      const int n = stream->readBytes(resp.body + total, cap - total);
      if (n <= 0) break;
      total += (size_t)n;
    }
  }

  resp.body[total] = '\0';
  resp.size = (uint16_t)total;

  if (available > (int)cap) {
    http.end();
    return TransportResult::ResponseTooLarge;
  }

  http.end();
  PSK_LOG_DEBUG("HTTP %d (%u bytes) untuk %s", status, (unsigned)total, req.url);
  return TransportResult::Ok;
}

}  // namespace psk
