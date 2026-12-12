// =====================================================================
//  http_client.h - minimal HTTP transport abstraction
// =====================================================================
//  Higher layers only see a request struct and a result enum, which
//  keeps the API/state logic testable on the host and lets the ESP32
//  implementation concentrate on HTTPSClient + certificate handling.
// =====================================================================
#pragma once

#include <cstddef>
#include <cstdint>

namespace psk {

// Outcome of a single HTTP transaction. Distinguishes "server answered
// with an error" from "we don't know what happened" so retries can be
// safe (retry only when the server surely did not commit the request).
enum class TransportResult : uint8_t {
  Ok,                // got a complete HTTP response (any status code)
  ConnectFailed,     // could not open TCP/TLS
  Timeout,           // request sent but no complete response (UNKNOWN)
  TlsError,          // certificate/handshake problem
  ResponseTooLarge,  // body exceeded the caller's buffer
  InternalError,     // URL/header malformed, allocation failure
};

struct HttpRequest {
  const char *url;              // full https:// URL
  const char *body;             // JSON body (nullptr => no body)
  const char *deviceId;         // sent as X-Device-Id
  const char *deviceToken;      // sent as X-Device-Token
  uint32_t timeoutMs;
};

struct HttpResponse {
  int status;
  uint16_t size;                // number of bytes read into body
  char *body;                   // null-terminated caller buffer
  uint16_t capacity;
};

class HttpClient {
 public:
  virtual ~HttpClient() = default;

  // Performs POST. The response body is copied into `resp.body`.
  // Never throws, never blocks longer than timeoutMs (best effort).
  virtual TransportResult post(const HttpRequest &req, HttpResponse &resp) = 0;

  // Best-effort millisecond clock used for measuring request duration.
  virtual uint32_t nowMs() = 0;
};

}  // namespace psk
