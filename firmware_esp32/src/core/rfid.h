// =====================================================================
//  rfid.h - 13.56MHz MIFARE reader abstraction
// =====================================================================
//  The core polls `pollUid()` frequently. Implementations of the MFRC522
//  driver handle the SPI details and card-removal logic.
// =====================================================================
#pragma once

#include <cstddef>
#include <cstdint>

namespace psk {

struct Uid {
  uint8_t bytes[10];   // max length for a MIFARE card (uidSize <= 10)
  uint8_t size;        // number of valid bytes (usually 4 or 7)
};

class RfidReader {
 public:
  virtual ~RfidReader() = default;

  // Returns false if the SPI/RC522 could not be initialised.
  virtual bool begin() = 0;

  // Non-blocking read attempt. On success fills `out` and returns true.
  // Should suppress the still-present card so we get exactly one event
  // per card placement; call markRemoved()/continue when the card leaves.
  virtual bool pollUid(uint32_t nowMs, Uid &out) = 0;

  // Forget the "same card present" flag; called after a transaction ends
  // so that the next placement is reported again.
  virtual void releaseCard() = 0;

  // Convert a Uid to an uppercase hex string without separators.
  // e.g. bytes {0xDE,0xAD,0x01,0x02} -> "DEAD0102"
  static void toHex(const Uid &uid, char *out, size_t outLen);
};

}  // namespace psk
