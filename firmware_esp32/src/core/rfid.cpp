// =====================================================================
//  rfid.cpp
// =====================================================================
#include "core/rfid.h"

#include <cstdio>

namespace psk {

void RfidReader::toHex(const Uid &uid, char *out, size_t outLen) {
  if (out == nullptr || outLen == 0) return;
  out[0] = '\0';
  static const char kDigits[] = "0123456789ABCDEF";
  const uint8_t size = uid.size > 10 ? 10 : uid.size;
  size_t pos = 0;
  for (uint8_t i = 0; i < size; ++i) {
    if (pos + 2 >= outLen) break;
    out[pos++] = kDigits[(uid.bytes[i] >> 4) & 0x0F];
    out[pos++] = kDigits[uid.bytes[i] & 0x0F];
  }
  out[pos] = '\0';
}

}  // namespace psk
