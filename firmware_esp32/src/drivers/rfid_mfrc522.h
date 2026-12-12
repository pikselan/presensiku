// =====================================================================
//  rfid_mfrc522.h - MFRC522 reader for the attendance firmware
// =====================================================================
//  Library: miguelbalboa/rfid 1.4.x (MFRC522).
//
//  Behaviour that matters for the state machine:
//   * A card that stays on the reader fires `pollUid()` exactly once
//     (`cardLatched_`), so a held card cannot generate a second scan.
//   * releaseCard() clears the latch once a transaction is finished.
//   * Only the UID is read. No member database or UID list is stored.
// =====================================================================
#pragma once

#include <MFRC522.h>

#include "config.h"
#include "core/rfid.h"

namespace psk {

class RfidMfrc522 : public RfidReader {
 public:
  bool begin() override;
  bool pollUid(uint32_t nowMs, Uid &out) override;
  void releaseCard() override;

  // True when the reader answered on SPI during begin().
  bool present() const { return initialized_; }

 private:
  MFRC522 mfrc522_{SS_PIN, RST_PIN};
  bool initialized_ = false;
  bool cardLatched_ = false;
  uint32_t lastPollMs_ = 0;
};

}  // namespace psk
