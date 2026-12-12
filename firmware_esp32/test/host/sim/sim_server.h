// =====================================================================
//  sim_server.h - scripted backend implementing docs/API_CONTRACT.md
// =====================================================================
//  Hooks: online flag, credential validity, card table, plus the
//  ability to simulate timeouts and 500s so the retry logic can be
//  exercised for real (including idempotency by transaction id).
// =====================================================================
#pragma once

#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "core/http_client.h"

namespace psk {
namespace sim {

struct FakeCard {
  std::string memberName;
  bool active = true;
  bool alreadyCheckedIn = false;
};

class FakeServer : public HttpClient {
 public:
  // ---- behaviour switches ----
  bool online = true;            // transport reachable
  bool rejectDevice = false;     // health -> invalid device
  bool deviceInactive = false;   // health -> device disabled
  int forceTimeout = 0;          // next N scan calls return Timeout
  int force500 = 0;              // next N scan calls return HTTP 500
  int latencyMs = 5;
  uint32_t connectFailMs = 200;   // time spent when the host is unreachable
  int32_t serverEpoch = 1765468800;  // 2025-12-11 12:00:00 UTC-ish

  // ---- data ----
  std::string deviceId = "DEV-01";
  std::string deviceToken = "TOKEN-ABCDEF";
  std::string deviceName = "Gerbang Utama";
  std::map<std::string, FakeCard> cards;
  std::set<std::string> processedTx;            // idempotency ledger
  std::vector<std::string> attendedUids;        // order of recorded scans
  std::vector<std::string> requestBodies;       // raw bodies (forensics)

  // ---- counters ----
  int healthCalls = 0;
  int heartbeatCalls = 0;
  int scanCalls = 0;
  int duplicateTxHits = 0;
  uint32_t clockMs = 0;

  void reset() {
    online = true;
    rejectDevice = false;
    deviceInactive = false;
    forceTimeout = 0;
    force500 = 0;
    processedTx.clear();
    attendedUids.clear();
    requestBodies.clear();
    healthCalls = heartbeatCalls = scanCalls = duplicateTxHits = 0;
  }

  uint32_t nowMs() override { return clockMs; }

  TransportResult post(const HttpRequest &req, HttpResponse &resp) override {
    clockMs += latencyMs;
    if (!online) {
      // A real TCP connect to a dead host burns a connection timeout, not
      // zero time. Model that so probe throttling is exercised honestly.
      clockMs += connectFailMs;
      return TransportResult::ConnectFailed;
    }
    if (req.deviceId == nullptr || req.deviceToken == nullptr) {
      return TransportResult::InternalError;
    }
    const std::string path = req.url ? req.url : "";
    const std::string body = req.body ? req.body : "";
    requestBodies.push_back(body);

    if (endsWith(path, "/api/v1/device/health")) return handleHealth(body, resp);
    if (endsWith(path, "/api/v1/device/heartbeat")) return handleHeartbeat(body, resp);
    if (endsWith(path, "/api/v1/attendance/scan")) return handleScan(body, resp);

    resp.status = 404;
    writeBody(resp, "{\"success\":false,\"error\":{\"code\":\"NOT_FOUND\"}}");
    return TransportResult::Ok;
  }

  // Helpers -----------------------------------------------------------
  static bool endsWith(const std::string &s, const std::string &suffix) {
    return s.size() >= suffix.size() &&
           s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
  }

  void writeBody(HttpResponse &resp, const std::string &json) {
    const size_t n = json.size() < (size_t)(resp.capacity - 1) ? json.size()
                                                              : (size_t)(resp.capacity - 1);
    memcpy(resp.body, json.data(), n);
    resp.body[n] = '\0';
    resp.size = (uint16_t)n;
  }

  static std::string field(const std::string &json, const char *key) {
    const std::string needle = std::string("\"") + key + "\":\"";
    size_t pos = json.find(needle);
    if (pos == std::string::npos) return "";
    pos += needle.size();
    size_t end = json.find('"', pos);
    if (end == std::string::npos) return "";
    return json.substr(pos, end - pos);
  }

  bool authorized(const std::string &body, const HttpRequest &) const {
    return field(body, "device_id") == deviceId &&
           field(body, "device_token") == deviceToken;
  }

  TransportResult handleHealth(const std::string &body, HttpResponse &resp) {
    healthCalls++;
    if (!authorized(body, {})) {
      resp.status = 401;
      writeBody(resp, envelopeError("INVALID_DEVICE", "unknown device"));
      return TransportResult::Ok;
    }
    if (rejectDevice) {
      resp.status = 401;
      writeBody(resp, envelopeError("INVALID_DEVICE", "unknown device"));
      return TransportResult::Ok;
    }
    if (deviceInactive) {
      resp.status = 403;
      writeBody(resp, envelopeError("DEVICE_INACTIVE", "device disabled"));
      return TransportResult::Ok;
    }
    resp.status = 200;
    char buf[256];
    snprintf(buf, sizeof(buf),
             "{\"success\":true,\"data\":{\"device_name\":\"%s\","
             "\"server_time\":%d,\"active\":true}}",
             deviceName.c_str(), (int)serverEpoch);
    writeBody(resp, buf);
    serverEpoch += 1;
    return TransportResult::Ok;
  }

  TransportResult handleHeartbeat(const std::string &body, HttpResponse &resp) {
    heartbeatCalls++;
    if (!authorized(body, {})) {
      resp.status = 401;
      writeBody(resp, envelopeError("INVALID_DEVICE", "unknown device"));
      return TransportResult::Ok;
    }
    resp.status = 200;
    char buf[128];
    snprintf(buf, sizeof(buf), "{\"success\":true,\"data\":{\"server_time\":%d}}",
             (int)serverEpoch);
    writeBody(resp, buf);
    return TransportResult::Ok;
  }

  TransportResult handleScan(const std::string &body, HttpResponse &resp) {
    scanCalls++;
    const std::string uid = field(body, "uid");
    const std::string tx = field(body, "transaction_id");

    if (forceTimeout > 0) {
      --forceTimeout;
      return TransportResult::Timeout;
    }
    if (force500 > 0) {
      --force500;
      resp.status = 500;
      writeBody(resp, "{\"success\":false,\"error\":{\"code\":\"ERROR\"}}");
      return TransportResult::Ok;
    }
    if (!authorized(body, {})) {
      resp.status = 401;
      writeBody(resp, envelopeError("INVALID_DEVICE", "unknown device"));
      return TransportResult::Ok;
    }

    // Idempotency: the same transaction id must not record twice.
    if (!tx.empty() && processedTx.count(tx)) {
      duplicateTxHits++;
      resp.status = 200;
      writeBody(resp, envelopeError("ALREADY_CHECKED_IN", "sudah tercatat"));
      return TransportResult::Ok;
    }

    auto it = cards.find(uid);
    if (it == cards.end()) {
      resp.status = 404;
      writeBody(resp, envelopeError("UNKNOWN_CARD", "kartu tidak terdaftar"));
      return TransportResult::Ok;
    }
    if (!it->second.active) {
      resp.status = 403;
      writeBody(resp, envelopeError("MEMBER_INACTIVE", "anggota tidak aktif"));
      return TransportResult::Ok;
    }
    if (it->second.alreadyCheckedIn) {
      resp.status = 409;
      writeBody(resp, envelopeError("ALREADY_CHECKED_IN", "sudah absen"));
      return TransportResult::Ok;
    }

    it->second.alreadyCheckedIn = true;
    attendedUids.push_back(uid);
    if (!tx.empty()) processedTx.insert(tx);
    resp.status = 200;
    char buf[256];
    snprintf(buf, sizeof(buf),
             "{\"success\":true,\"data\":{\"member_name\":\"%s\","
             "\"type\":\"check_in\",\"message\":\"absensi tercatat\","
             "\"server_time\":%d}}",
             it->second.memberName.c_str(), (int)serverEpoch);
    writeBody(resp, buf);
    serverEpoch += 2;
    return TransportResult::Ok;
  }

  static std::string envelopeError(const char *code, const char *message) {
    char buf[192];
    snprintf(buf, sizeof(buf),
             "{\"success\":false,\"error\":{\"code\":\"%s\",\"message\":\"%s\"}}",
             code, message);
    return buf;
  }
};

}  // namespace sim
}  // namespace psk
