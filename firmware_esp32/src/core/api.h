// =====================================================================
//  api.h - REST contract for the Presensiku backend (VPS)
// =====================================================================
//  Endpoints (see docs/API_CONTRACT.md):
//    POST /api/v1/device/health
//    POST /api/v1/device/heartbeat
//    POST /api/v1/attendance/scan
//
//  All requests are JSON, authenticated with the device identity via
//  headers:
//    X-Device-Id:    <device id>
//    X-Device-Token: <device token>
//  The identity is ALSO included in the JSON body for backends that
//  prefer body based auth. Both are validated server-side.
//
//  Success envelope:
//    { "success": true,  "data": { ... } }
//  Error envelope:
//    { "success": false, "error": { "code": "...", "message": "..." } }
// =====================================================================
#pragma once

#include <cstddef>
#include <cstdint>

namespace psk {

// ---------------------------------------------------------------------
//  Response statuses from /api/v1/attendance/scan
// ---------------------------------------------------------------------
enum class ScanStatus : uint8_t {
  Success,            // absensi tercatat
  UnknownCard,        // UID tidak terdaftar
  MemberInactive,     // anggota tidak aktif / dinonaktifkan
  AlreadyCheckedIn,   // sudah absen (masuk) hari ini
  AlreadyCheckedOut,  // sudah absen (keluar) hari ini
  Rejected,           // ditolak oleh aturan server (di luar jam, dsb.)
  InvalidDevice,      // device id/token tidak valid
  DeviceInactive,     // perangkat dinonaktifkan admin
  RateLimited,        // terlalu banyak scan per detik
  ServerError,        // 5xx / body rusak -> TIDAK boleh dianggap sukses
  Offline,            // tidak ada koneksi; absensi TIDAK dicatat
  Timeout,            // request terkirim, hasil tidak diketahui
  ProtocolError       // JSON tidak sesuai kontrak
};

bool isScanSuccess(ScanStatus s);
// True when the request definitely did NOT create an attendance record.
bool isDefinitelyNotRecorded(ScanStatus s);

// ---------------------------------------------------------------------
//  Health / heartbeat summary
// ---------------------------------------------------------------------
enum class HealthStatus : uint8_t { Ok, Invalid, Inactive, Network, Server, Protocol };

struct HealthInfo {
  HealthStatus status;
  bool deviceActive;
  int32_t serverEpoch;      // server time (epoch seconds), 0 when absent
  char deviceName[32];      // display name from server (may be empty)
  char message[56];         // server's human message (may be empty)
};

// Detail of a successful/unsuccessful scan, ready for the LCD.
struct ScanResult {
  ScanStatus status;
  uint8_t kind;             // AttendanceKind
  char memberName[33];
  char message[57];
  int32_t serverEpoch;      // authoritative timestamp (present on Success)
};

// Optional shift/attendance kind reported by the server; display only.
enum AttendanceKind : uint8_t {
  KindNone = 0,
  KindCheckIn = 1,
  KindCheckOut = 2,
};

// ---------------------------------------------------------------------
//  JSON parsing helpers (return false on anything unexpected)
// ---------------------------------------------------------------------
// Wraps ArduinoJson so callers avoid template soup in the app layer.
namespace json {
bool parseHealth(const char *body, size_t len, int httpStatus, HealthInfo &out);
bool parseScan(const char *body, size_t len, int httpStatus, ScanResult &out);
// Extracts "server_time" (epoch seconds) from any health/scan response.
bool extractServerEpoch(const char *body, size_t len, int32_t &epochOut);
}  // namespace json

}  // namespace psk
