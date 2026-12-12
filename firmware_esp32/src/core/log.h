// =====================================================================
//  log.h - small logging facade (never logs secrets)
// =====================================================================
//  Rules enforced by convention in the call sites:
//   * Device token, Wi-Fi password and AP password are NEVER logged.
//   * UID is logged (not secret).
//   * Response bodies are only logged when DEBUG_LOG == 1.
// =====================================================================
#pragma once

#include <cstdarg>
#include <cstddef>
#include <cstdio>

namespace psk {

enum class LogLevel : int { Debug = 0, Info, Warn, Error };

using LogSink = void (*)(LogLevel level, const char *line);

void logSetSink(LogSink sink);
void logSetMinLevel(LogLevel level);
void logPrintf(LogLevel level, const char *fmt, ...);

#ifndef DEBUG_LOG
#define DEBUG_LOG 0
#endif

}  // namespace psk

#define PSK_LOG_DEBUG(...)                                 \
  do {                                                     \
    if (DEBUG_LOG) psk::logPrintf(psk::LogLevel::Debug, __VA_ARGS__); \
  } while (0)
#define PSK_LOG_INFO(...) psk::logPrintf(psk::LogLevel::Info, __VA_ARGS__)
#define PSK_LOG_WARN(...) psk::logPrintf(psk::LogLevel::Warn, __VA_ARGS__)
#define PSK_LOG_ERROR(...) psk::logPrintf(psk::LogLevel::Error, __VA_ARGS__)
