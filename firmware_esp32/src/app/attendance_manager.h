// =====================================================================
//  attendance_manager.h - turns a card UID into a server decision
// =====================================================================
//  Responsibilities:
//   * UID normalisation and in-memory de-duplication of the *same* card
//     held on the reader.
//   * Transaction id lifecycle so an unknown-outcome retry reuses the
//     SAME transaction id (server-side idempotency).
//   * A single bounded retry after a timeout; never queues offline.
//
//  Explicitly NOT implemented: offline attendance. If the server is not
//  reachable the scan is reported as failed and nothing is persisted.
// =====================================================================
#pragma once

#include <cstdint>

#include "core/api.h"
#include "core/api_client.h"
#include "config.h"
#include "core/rfid.h"

namespace psk {

class AttendanceManager {
 public:
  explicit AttendanceManager(ApiClient &api) : api_(api) {}

  // Prepare an attempt. Returns false if the UID is empty/malformed.
  bool begin(const Uid &uid, uint32_t nowMs);

  // UID as normalised uppercase hex (valid after begin()).
  const char *uidHex() const { return uidHex_; }
  const char *transactionId() const { return transactionId_; }

  // Number of HTTP attempts already made for this transaction.
  uint8_t attempts() const { return attempts_; }

  // Perform (or continue) the request. Non-blocking overall: the HTTP
  // call inside blocks for at most the configured timeout, but the
  // caller is in a request state and the UI stays consistent.
  ScanResult perform(uint32_t nowMs);

  // True when another attempt is allowed after a definite "unknown".
  bool shouldRetry(const ScanResult &result) const;

  // Mark the transaction as finished; enables duplicate suppression.
  void finish(uint32_t nowMs);

  // Called when the card was physically removed from the reader.
  void cardRemoved() { cardStillPresent_ = false; }

  // Returns true (and copies the hex) if `uidHex` was the last UID that
  // already produced a decision within the cooldown window.
  bool isDuplicate(const Uid &uid, uint32_t nowMs) const;

  // Timestamp of the last completed decision (for LCD standby timing).
  uint32_t lastResultAt() const { return lastResultAt_; }

 private:
  ApiClient &api_;
  char uidHex_[2 * RFID_UID_MAX_LEN + 1]{};
  char transactionId_[40]{};
  uint8_t attempts_ = 0;
  bool cardStillPresent_ = true;
  uint32_t startedAt_ = 0;
  uint32_t lastResultAt_ = 0;
  // Dedupe ring of recent UID strings.
  char recent_[SCAN_DEDUPE_STORE][2 * RFID_UID_MAX_LEN + 1]{};
  uint32_t recentAt_[SCAN_DEDUPE_STORE]{};
  uint8_t recentHead_ = 0;
};

}  // namespace psk
