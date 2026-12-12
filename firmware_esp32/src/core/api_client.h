// =====================================================================
//  api_client.h - builds requests and interprets responses
// =====================================================================
//  Layering:
//    ApiClient  <- HTTP transport (HttpClient) + Settings
//  ApiClient is platform independent: the ESP32 specifics live in
//  platform/esp32/http_client_esp32.cpp, so the request/response logic
//  can be exercised on the host against a simulated server.
//
//  Design rules enforced here:
//   * Device ID/Token never logged.
//   * HTTP 200 is NOT success: the JSON envelope is authoritative.
//   * Every scan carries a client-generated transaction_id so a retry
//     after an unknown outcome reuses the same id (no duplicates).
//   * The server's clock, not the ESP32 clock, is used for display.
// =====================================================================
#pragma once

#include <cstdint>

#include "core/api.h"
#include "core/http_client.h"
#include "core/settings.h"

namespace psk {

// Generates unique, sortable transaction ids suitable for idempotent
// retries. Format: "<deviceid-hash>-<epochhex>-<counter>-<rand>".
class TransactionId {
 public:
  // Called once when the device boots (seed). Not secret.
  static void seed(uint32_t entropy);
  // Builds the next id into `out`. Returns false if it cannot fit.
  static bool next(char *out, size_t outLen);
  // Reset counter (used by tests).
  static void resetForTests();

 private:
  static uint32_t counter_;
  static uint32_t bootTag_;
};

class ApiClient {
 public:
  ApiClient(HttpClient &http, const Settings &settings, char *scratchBuffer,
             size_t scratchSize);

  // POST /api/v1/device/health
  HealthInfo checkHealth(uint32_t nowMs, bool force = false);

  // POST /api/v1/device/heartbeat ; returns true when acknowledged.
  bool sendHeartbeat(uint32_t nowMs, int32_t &serverEpochOut);

  // POST /api/v1/attendance/scan
  // `uidHex` must already be normalised. `transactionId` is caller owned
  // so the same id can be retried after an unknown outcome.
  ScanResult scan(const char *uidHex, const char *transactionId, uint32_t nowMs);

  // Applies a newer server time (epoch seconds). Only used to keep the
  // local clock roughly aligned for display and TLS. Never used as the
  // official attendance timestamp.
  void applyServerTime(int32_t serverEpoch, uint32_t nowMs);
  uint64_t estimatedServerEpoch(uint32_t nowMs) const;

  struct Stats {
    uint32_t requests;
    uint32_t failures;
    uint32_t lastLatencyMs;
    int lastStatus;
  };
  const Stats &stats() const { return stats_; }

 private:
  TransportResult post(const char *path, const char *body, HttpResponse &resp);
  const char *baseUrl() const { return settings_.serverUrl; }

  HttpClient &http_;
  const Settings &settings_;
  char *body_;
  size_t bodySize_;
  Stats stats_{};
  bool hasServerTime_ = false;
  int32_t serverEpochBase_ = 0;
  uint32_t serverEpochAtMs_ = 0;
};

}  // namespace psk
