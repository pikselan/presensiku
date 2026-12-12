// =====================================================================
//  log.cpp
// =====================================================================
#include "core/log.h"

#include <cstring>

namespace psk {

namespace {
LogSink g_sink = nullptr;
LogLevel g_min = LogLevel::Info;
const char *levelTag(LogLevel level) {
  switch (level) {
    case LogLevel::Debug:
      return "D";
    case LogLevel::Info:
      return "I";
    case LogLevel::Warn:
      return "W";
    case LogLevel::Error:
      return "E";
  }
  return "?";
}
}  // namespace

void logSetSink(LogSink sink) { g_sink = sink; }
void logSetMinLevel(LogLevel level) { g_min = level; }

void logPrintf(LogLevel level, const char *fmt, ...) {
  if (g_sink == nullptr) return;
  if (static_cast<int>(level) < static_cast<int>(g_min)) return;

  char buffer[192];
  int n = snprintf(buffer, sizeof(buffer), "[%s] ", levelTag(level));
  if (n < 0 || static_cast<size_t>(n) >= sizeof(buffer)) return;

  va_list args;
  va_start(args, fmt);
  vsnprintf(buffer + n, sizeof(buffer) - static_cast<size_t>(n), fmt, args);
  va_end(args);

  g_sink(level, buffer);
}

}  // namespace psk
