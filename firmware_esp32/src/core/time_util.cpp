// =====================================================================
//  time_util.cpp
// =====================================================================
#include "core/time_util.h"

#include <cstdio>

namespace psk {

namespace {

// Days since 1970-01-01 -> civil date (Howard Hinnant's algorithm).
void civilFromDays(int64_t z, int &year, unsigned &month, unsigned &day) {
  z += 719468;
  const int64_t era = (z >= 0 ? z : z - 146096) / 146097;
  const unsigned doe = (unsigned)(z - era * 146097);           // [0, 146096]
  const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const int64_t y = (int64_t)yoe + era * 400;
  const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);  // [0, 365]
  const unsigned mp = (5 * doy + 2) / 153;                       // [0, 11]
  day = doy - (153 * mp + 2) / 5 + 1;                            // [1, 31]
  month = mp < 10 ? mp + 3 : mp - 9;                             // [1, 12]
  year = (int)(y + (month <= 2));
}

void splitTime(uint64_t epochSeconds, int &year, unsigned &month,
               unsigned &day, unsigned &hour, unsigned &minute,
               unsigned &second) {
  const uint64_t days = epochSeconds / 86400ULL;
  uint64_t rem = epochSeconds % 86400ULL;
  hour = (unsigned)(rem / 3600ULL);
  minute = (unsigned)((rem % 3600ULL) / 60ULL);
  second = (unsigned)(rem % 60ULL);
  civilFromDays((int64_t)days, year, month, day);
}

}  // namespace

void formatDateTime(uint64_t epochSeconds, char *out, size_t outLen) {
  if (out == nullptr || outLen == 0) return;
  if (epochSeconds == 0) {
    snprintf(out, outLen, "--:--");
    return;
  }
  int year;
  unsigned month, day, h, m, s;
  splitTime(epochSeconds, year, month, day, h, m, s);
  snprintf(out, outLen, "%04d-%02u-%02u %02u:%02u:%02u", year, month, day, h, m, s);
}

void formatClock(uint64_t epochSeconds, char *out, size_t outLen) {
  if (out == nullptr || outLen == 0) return;
  if (epochSeconds == 0) {
    snprintf(out, outLen, "--:--:--");
    return;
  }
  int year;
  unsigned month, day, h, m, s;
  splitTime(epochSeconds, year, month, day, h, m, s);
  snprintf(out, outLen, "%02u:%02u:%02u", h, m, s);
}

}  // namespace psk
