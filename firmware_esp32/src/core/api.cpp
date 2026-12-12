// =====================================================================
//  api.cpp - response parsing implementing the documented contract
// =====================================================================
#include "core/api.h"

#include <ArduinoJson.h>

#include <cstring>

namespace psk {

bool isScanSuccess(ScanStatus s) { return s == ScanStatus::Success; }

bool isDefinitelyNotRecorded(ScanStatus s) {
  switch (s) {
    case ScanStatus::UnknownCard:
    case ScanStatus::MemberInactive:
    case ScanStatus::AlreadyCheckedIn:
    case ScanStatus::AlreadyCheckedOut:
    case ScanStatus::Rejected:
    case ScanStatus::InvalidDevice:
    case ScanStatus::DeviceInactive:
    case ScanStatus::RateLimited:
    case ScanStatus::ProtocolError:
    case ScanStatus::ServerError:
    case ScanStatus::Offline:
      return true;
    case ScanStatus::Success:
    case ScanStatus::Timeout:
      return false;
  }
  return false;
}

namespace {

void copyStr(char *dst, size_t dstLen, const char *src) {
  if (dstLen == 0) return;
  if (src == nullptr) {
    dst[0] = '\0';
    return;
  }
  size_t i = 0;
  for (; i + 1 < dstLen && src[i] != '\0'; ++i) dst[i] = src[i];
  dst[i] = '\0';
}

// Reads the common envelope. Returns true if we have a usable document
// whose `success` flag we can trust.
bool readEnvelope(JsonDocument &doc) {
  JsonVariant success = doc["success"];
  return success.is<bool>();
}

ScanStatus mapCode(const char *code) {
  if (code == nullptr || code[0] == '\0') return ScanStatus::ProtocolError;
  struct Entry {
    const char *code;
    ScanStatus status;
  };
  static const Entry kMap[] = {
      {"SUCCESS", ScanStatus::Success},
      {"OK", ScanStatus::Success},
      {"UNKNOWN_CARD", ScanStatus::UnknownCard},
      {"CARD_NOT_FOUND", ScanStatus::UnknownCard},
      {"NOT_REGISTERED", ScanStatus::UnknownCard},
      {"MEMBER_INACTIVE", ScanStatus::MemberInactive},
      {"MEMBER_NOT_ACTIVE", ScanStatus::MemberInactive},
      {"INACTIVE_MEMBER", ScanStatus::MemberInactive},
      {"ALREADY_CHECK_IN", ScanStatus::AlreadyCheckedIn},
      {"ALREADY_CHECKED_IN", ScanStatus::AlreadyCheckedIn},
      {"ALREADY_CHECKED_OUT", ScanStatus::AlreadyCheckedOut},
      {"ALREADY_ATTENDED", ScanStatus::AlreadyCheckedIn},
      {"ATTENDANCE_REJECTED", ScanStatus::Rejected},
      {"REJECTED", ScanStatus::Rejected},
      {"OUTSIDE_SCHEDULE", ScanStatus::Rejected},
      {"INVALID_DEVICE", ScanStatus::InvalidDevice},
      {"DEVICE_UNAUTHORIZED", ScanStatus::InvalidDevice},
      {"UNAUTHORIZED", ScanStatus::InvalidDevice},
      {"DEVICE_INACTIVE", ScanStatus::DeviceInactive},
      {"RATE_LIMITED", ScanStatus::RateLimited},
      {"ERROR", ScanStatus::ServerError},
  };
  for (const auto &e : kMap) {
    if (strcmp(code, e.code) == 0) return e.status;
  }
  return ScanStatus::Rejected;
}

}  // namespace

namespace json {

bool parseHealth(const char *body, size_t len, int httpStatus, HealthInfo &out) {
  out.status = HealthStatus::Server;
  out.deviceActive = false;
  out.serverEpoch = 0;
  out.deviceName[0] = '\0';
  out.message[0] = '\0';

  if (body == nullptr || len == 0) return false;

  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, body, len);
  if (err) {
    out.status = HealthStatus::Protocol;
    return false;
  }

  // server time is optional but very useful
  JsonVariant st = doc["data"]["server_time"];
  if (st.is<int64_t>() || st.is<long>() || st.is<int>()) {
    out.serverEpoch = st.as<int32_t>();
  } else {
    JsonVariant st2 = doc["server_time"];
    if (st2.is<int32_t>()) out.serverEpoch = st2.as<int32_t>();
  }

  if (httpStatus == 401 || httpStatus == 403) {
    out.status = HealthStatus::Invalid;
    return true;
  }
  if (httpStatus >= 500 || httpStatus == 0) {
    out.status = HealthStatus::Server;
    return false;
  }

  if (!readEnvelope(doc)) {
    out.status = HealthStatus::Protocol;
    return false;
  }
  if (doc["success"].as<bool>() == false) {
    const char *code = doc["error"]["code"] | "";
    copyStr(out.message, sizeof(out.message), doc["error"]["message"] | "");
    if (strcmp(code, "DEVICE_INACTIVE") == 0) {
      out.status = HealthStatus::Inactive;
    } else if (strcmp(code, "INVALID_DEVICE") == 0 ||
               strcmp(code, "DEVICE_UNAUTHORIZED") == 0 ||
               strcmp(code, "UNAUTHORIZED") == 0) {
      out.status = HealthStatus::Invalid;
    } else {
      out.status = HealthStatus::Server;
    }
    return out.status == HealthStatus::Inactive || out.status == HealthStatus::Invalid;
  }

  out.deviceActive = true;
  copyStr(out.deviceName, sizeof(out.deviceName), doc["data"]["device_name"] | "");
  copyStr(out.message, sizeof(out.message), doc["data"]["message"] | "");
  out.status = HealthStatus::Ok;
  return true;
}

bool parseScan(const char *body, size_t len, int httpStatus, ScanResult &out) {
  out.status = ScanStatus::ProtocolError;
  out.kind = KindNone;
  out.memberName[0] = '\0';
  out.message[0] = '\0';
  out.serverEpoch = 0;

  if (httpStatus == 429) {
    out.status = ScanStatus::RateLimited;
    return false;
  }
  // A 5xx means the request was not processed successfully, whatever the
  // body claims. Never let a gateway/proxy error page forge a success.
  if (httpStatus >= 500) {
    out.status = ScanStatus::ServerError;
    return false;
  }
  if (body == nullptr || len == 0) {
    // No body: fall back to the HTTP status alone.
    if (httpStatus == 401 || httpStatus == 403) {
      out.status = ScanStatus::InvalidDevice;
    } else if (httpStatus >= 500) {
      out.status = ScanStatus::ServerError;
    } else {
      out.status = ScanStatus::ProtocolError;
    }
    return false;
  }

  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, body, len);
  if (err) {
    if (httpStatus == 401 || httpStatus == 403) {
      out.status = ScanStatus::InvalidDevice;
    } else if (httpStatus >= 500) {
      out.status = ScanStatus::ServerError;
    } else {
      out.status = ScanStatus::ProtocolError;
    }
    return false;
  }

  JsonVariant st = doc["data"]["server_time"];
  if (!st.isNull()) out.serverEpoch = st.as<int32_t>();
  if (out.serverEpoch == 0) {
    JsonVariant st2 = doc["server_time"];
    if (!st2.isNull()) out.serverEpoch = st2.as<int32_t>();
  }

  if (!readEnvelope(doc)) {
    // Malformed envelope: use the HTTP status as the only signal.
    if (httpStatus == 401 || httpStatus == 403) {
      out.status = ScanStatus::InvalidDevice;
    } else if (httpStatus >= 500) {
      out.status = ScanStatus::ServerError;
    } else {
      out.status = ScanStatus::ProtocolError;
    }
    return false;
  }

  const bool ok = doc["success"].as<bool>();
  if (ok) {
    out.status = ScanStatus::Success;
    copyStr(out.memberName, sizeof(out.memberName), doc["data"]["member_name"] | "");
    copyStr(out.message, sizeof(out.message), doc["data"]["message"] | "");
    const char *kind = doc["data"]["type"] | "";
    if (strcmp(kind, "check_in") == 0 || strcmp(kind, "CHECK_IN") == 0 ||
        strcmp(kind, "in") == 0 || strcmp(kind, "IN") == 0) {
      out.kind = KindCheckIn;
    } else if (strcmp(kind, "check_out") == 0 || strcmp(kind, "CHECK_OUT") == 0 ||
               strcmp(kind, "out") == 0 || strcmp(kind, "OUT") == 0) {
      out.kind = KindCheckOut;
    }
    return true;
  }

  // ---- error path: the body's error code is authoritative ----
  // HTTP 403 can mean MEMBER_INACTIVE, and HTTP 200 can carry a
  // rejection, so the status line alone is never trusted.
  const char *code = doc["error"]["code"] | "";
  copyStr(out.message, sizeof(out.message), doc["error"]["message"] | "");
  copyStr(out.memberName, sizeof(out.memberName),
          doc["error"]["member_name"] | doc["data"]["member_name"] | "");
  out.status = mapCode(code);
  if (out.status == ScanStatus::ProtocolError) {
    if (httpStatus == 401 || httpStatus == 403) {
      out.status = ScanStatus::InvalidDevice;
    } else if (httpStatus >= 500) {
      out.status = ScanStatus::ServerError;
    } else {
      out.status = ScanStatus::Rejected;
    }
  }
  return false;
}

bool extractServerEpoch(const char *body, size_t len, int32_t &epochOut) {
  epochOut = 0;
  if (body == nullptr || len == 0) return false;
  JsonDocument doc;
  if (deserializeJson(doc, body, len)) return false;
  JsonVariant st = doc["data"]["server_time"];
  if (st.isNull()) st = doc["server_time"];
  if (st.isNull()) return false;
  epochOut = st.as<int32_t>();
  return epochOut > 0;
}

}  // namespace json
}  // namespace psk
