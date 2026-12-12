// =====================================================================
//  attendance_manager.cpp
// =====================================================================
#include "app/attendance_manager.h"

#include <cstring>

namespace psk {

namespace {
constexpr uint8_t kMaxAttempts = 2;  // initial + one retry on unknown outcome
constexpr uint32_t kRetryDelayMs = 500;
}  // namespace

bool AttendanceManager::begin(const Uid &uid, uint32_t nowMs) {
  if (uid.size == 0 || uid.size > RFID_UID_MAX_LEN) return false;
  RfidReader::toHex(uid, uidHex_, sizeof(uidHex_));
  if (uidHex_[0] == '\0') return false;

  if (!TransactionId::next(transactionId_, sizeof(transactionId_))) {
    return false;
  }
  attempts_ = 0;
  cardStillPresent_ = true;
  startedAt_ = nowMs;
  return true;
}

ScanResult AttendanceManager::perform(uint32_t nowMs) {
  ScanResult result = api_.scan(uidHex_, transactionId_, nowMs);
  if (attempts_ < 255) attempts_++;
  return result;
}

bool AttendanceManager::shouldRetry(const ScanResult &result) const {
  // Retry ONLY when we know the request may have reached the server but
  // the outcome is unknown, and only once. Reusing transaction_id makes
  // this idempotent server-side. Everything else is final.
  if (attempts_ >= kMaxAttempts) return false;
  return result.status == ScanStatus::Timeout;
}

void AttendanceManager::finish(uint32_t nowMs) {
  lastResultAt_ = nowMs;
  // Remember this UID so the card lying on the reader does not retrigger.
  strncpy(recent_[recentHead_], uidHex_, sizeof(recent_[recentHead_]) - 1);
  recent_[recentHead_][sizeof(recent_[recentHead_]) - 1] = '\0';
  recentAt_[recentHead_] = nowMs;
  recentHead_ = (uint8_t)((recentHead_ + 1) % SCAN_DEDUPE_STORE);
}

bool AttendanceManager::isDuplicate(const Uid &uid, uint32_t nowMs) const {
  char hex[2 * RFID_UID_MAX_LEN + 1];
  RfidReader::toHex(uid, hex, sizeof(hex));
  for (uint8_t i = 0; i < SCAN_DEDUPE_STORE; ++i) {
    if (recent_[i][0] == '\0') continue;
    if (strcmp(recent_[i], hex) != 0) continue;
    if ((uint32_t)(nowMs - recentAt_[i]) < RFID_COOLDOWN_MS) return true;
  }
  return false;
}

}  // namespace psk
