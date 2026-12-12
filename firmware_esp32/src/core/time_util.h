// =====================================================================
//  time_util.h - millis-based non-blocking helper + time formatting
// =====================================================================
#pragma once

#include <cstddef>
#include <cstdint>

namespace psk {

// Simple elapsed-time helper. Safe across millis() rollover.
class Timer {
 public:
  explicit Timer(uint32_t intervalMs = 0U) : interval_(intervalMs), last_(0U) {}

  void setInterval(uint32_t intervalMs) { interval_ = intervalMs; }

  // returns true once per interval; resets the internal counter.
  bool expired(uint32_t nowMs) {
    if ((uint32_t)(nowMs - last_) >= interval_) {
      last_ = nowMs;
      return true;
    }
    return false;
  }

  void restart(uint32_t nowMs) { last_ = nowMs; }
  uint32_t since(uint32_t nowMs) const { return (uint32_t)(nowMs - last_); }

 private:
  uint32_t interval_;
  uint32_t last_;
};

// Independent (non-consuming) elapsed check for external timestamps.
inline bool elapsed(uint32_t nowMs, uint32_t sinceMs, uint32_t intervalMs) {
  return (uint32_t)(nowMs - sinceMs) >= intervalMs;
}

// epoch (detik sejak 1970, diisi dari server) -> "YYYY-MM-DD HH:MM:SS"
// Waktu transaksi resmi tetap milik server; ini hanya untuk tampilan.
void formatDateTime(uint64_t epochSeconds, char *out, size_t outLen);
void formatClock(uint64_t epochSeconds, char *out, size_t outLen);

}  // namespace psk
