// =====================================================================
//  api_client.cpp
// =====================================================================
#include "core/api_client.h"

#include <ArduinoJson.h>

#include "config.h"

#include <cstdio>
#include <cstring>

namespace psk {

namespace {
constexpr size_t kResponseCapacity = 768;
constexpr uint32_t kHeartbeatTimeoutMs = 5000;
}  // namespace

// ---------------------------------------------------------------------
//  TransactionId
// ---------------------------------------------------------------------
uint32_t TransactionId::counter_ = 0;
uint32_t TransactionId::bootTag_ = 1;

void TransactionId::seed(uint32_t entropy) {
  bootTag_ = entropy == 0 ? 1U : entropy;
  counter_ = 0;
}

void TransactionId::resetForTests() { counter_ = 0; }

bool TransactionId::next(char *out, size_t outLen) {
  if (out == nullptr || outLen < 24) return false;
  // 36-bit-ish space: 8 hex boot tag + 6 hex counter + 4 hex wrap count
  uint32_t count = ++counter_;
  if (counter_ > 0x00FFFFFFU) counter_ = 0;
  int n = snprintf(out, outLen, "%08lX-%06lX-%04lX", (unsigned long)(bootTag_),
                   (unsigned long)(count & 0x00FFFFFFU),
                   (unsigned long)((count >> 24) & 0xFFFFU));
  return n > 0 && static_cast<size_t>(n) < outLen;
}

// ---------------------------------------------------------------------
//  ApiClient
// ---------------------------------------------------------------------
ApiClient::ApiClient(HttpClient &http, const Settings &settings,
                     char *scratchBuffer, size_t scratchSize)
    : http_(http),
      settings_(settings),
      body_(scratchBuffer),
      bodySize_(scratchSize) {}

TransportResult ApiClient::post(const char *path, const char *body,
                                HttpResponse &resp) {
  if (body_ == nullptr || bodySize_ < kResponseCapacity) {
    stats_.failures++;
    return TransportResult::InternalError;
  }
  if (settings_.serverUrl[0] == '\0') {
    stats_.failures++;
    return TransportResult::ConnectFailed;
  }

  char url[kUrlMax + 64];
  int n = snprintf(url, sizeof(url), "%s%s", settings_.serverUrl, path);
  if (n <= 0 || static_cast<size_t>(n) >= sizeof(url)) {
    stats_.failures++;
    return TransportResult::InternalError;
  }

  HttpRequest req{};
  req.url = url;
  req.body = body;
  req.deviceId = settings_.deviceId;
  req.deviceToken = settings_.deviceToken;
  req.timeoutMs = SERVER_HTTP_TIMEOUT_MS;

  resp.body = body_;
  resp.capacity = static_cast<uint16_t>(kResponseCapacity);
  resp.size = 0;
  resp.status = 0;

  const uint32_t started = http_.nowMs();
  TransportResult result = http_.post(req, resp);
  stats_.requests++;
  stats_.lastLatencyMs = http_.nowMs() - started;
  stats_.lastStatus = resp.status;
  if (result != TransportResult::Ok) stats_.failures++;
  return result;
}

HealthInfo ApiClient::checkHealth(uint32_t nowMs, bool force) {
  (void)force;
  HealthInfo info{};
  info.status = HealthStatus::Network;
  info.deviceActive = false;
  info.serverEpoch = 0;
  info.deviceName[0] = '\0';
  info.message[0] = '\0';

  char body[192];
  snprintf(body, sizeof(body),
           "{\"device_id\":\"%s\",\"device_token\":\"%s\"}", settings_.deviceId,
           settings_.deviceToken);

  HttpResponse resp{};
  TransportResult tr = post(API_PATH_HEALTH, body, resp);
  if (tr != TransportResult::Ok) {
    info.status = (tr == TransportResult::TlsError) ? HealthStatus::Server
                                                    : HealthStatus::Network;
    return info;
  }

  HealthInfo parsed{};
  json::parseHealth(resp.body, resp.size, resp.status, parsed);
  parsed.serverEpoch = 0;
  int32_t epoch = 0;
  if (json::extractServerEpoch(resp.body, resp.size, epoch)) {
    parsed.serverEpoch = epoch;
    applyServerTime(epoch, nowMs);
  }
  return parsed;
}

bool ApiClient::sendHeartbeat(uint32_t nowMs, int32_t &serverEpochOut) {
  serverEpochOut = 0;
  char body[192];
  snprintf(body, sizeof(body),
           "{\"device_id\":\"%s\",\"device_token\":\"%s\"}", settings_.deviceId,
           settings_.deviceToken);

  HttpResponse resp{};
  TransportResult tr = post(API_PATH_HEARTBEAT, body, resp);
  if (tr != TransportResult::Ok) return false;

  int32_t epoch = 0;
  if (json::extractServerEpoch(resp.body, resp.size, epoch)) {
    serverEpochOut = epoch;
    applyServerTime(epoch, nowMs);
  }

  // 204 (no content) is fine for a heartbeat; a JSON body must confirm.
  if (resp.status == 204) return true;
  if (resp.size == 0) return resp.status >= 200 && resp.status < 300;

  JsonDocument doc;
  if (deserializeJson(doc, resp.body, resp.size)) return false;
  JsonVariant success = doc["success"];
  if (success.is<bool>()) return success.as<bool>();
  return resp.status >= 200 && resp.status < 300;
}

ScanResult ApiClient::scan(const char *uidHex, const char *transactionId,
                           uint32_t nowMs) {
  ScanResult result{};
  result.status = ScanStatus::ProtocolError;
  result.kind = KindNone;
  result.memberName[0] = '\0';
  result.message[0] = '\0';
  result.serverEpoch = 0;

  // {"device_id":..,"device_token":..,"uid":"..","transaction_id":".."}
  char body[384];
  int n = snprintf(body, sizeof(body),
                   "{\"device_id\":\"%s\",\"device_token\":\"%s\",\"uid\":\"%s\","
                   "\"transaction_id\":\"%s\"}",
                   settings_.deviceId, settings_.deviceToken, uidHex,
                   transactionId);
  if (n <= 0 || static_cast<size_t>(n) >= sizeof(body)) {
    result.status = ScanStatus::ProtocolError;
    return result;
  }

  HttpResponse resp{};
  TransportResult tr = post(API_PATH_SCAN, body, resp);

  switch (tr) {
    case TransportResult::Ok:
      break;
    case TransportResult::Timeout:
      result.status = ScanStatus::Timeout;
      return result;
    case TransportResult::TlsError:
      result.status = ScanStatus::ServerError;
      return result;
    case TransportResult::ResponseTooLarge:
      result.status = ScanStatus::ProtocolError;
      return result;
    case TransportResult::ConnectFailed:
    case TransportResult::InternalError:
      result.status = ScanStatus::Offline;
      return result;
  }

  if (!json::parseScan(resp.body, resp.size, resp.status, result)) {
    // Ensure Status was not left as Success by a half-parsed body.
    if (!isScanSuccess(result.status) && result.status == ScanStatus::ProtocolError) {
      result.status = ScanStatus::ProtocolError;
    }
  }

  int32_t epoch = 0;
  if (json::extractServerEpoch(resp.body, resp.size, epoch)) {
    result.serverEpoch = epoch;
    applyServerTime(epoch, nowMs);
  }
  return result;
}

void ApiClient::applyServerTime(int32_t serverEpoch, uint32_t nowMs) {
  if (serverEpoch <= 0) return;
  serverEpochBase_ = serverEpoch;
  serverEpochAtMs_ = nowMs;
  hasServerTime_ = true;
}

uint64_t ApiClient::estimatedServerEpoch(uint32_t nowMs) const {
  if (!hasServerTime_) return 0;
  return static_cast<uint64_t>(serverEpochBase_) +
         (uint32_t)(nowMs - serverEpochAtMs_) / 1000U;
}

}  // namespace psk
