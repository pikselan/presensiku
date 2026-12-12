// =====================================================================
//  url.h - server URL helpers
// =====================================================================
#pragma once

#include <cstddef>

namespace psk {

// Accepts only absolute http(s) URLs with a host, e.g.
//   https://api.example.com  -> true
//   https://api.example.com/api -> true
//   ftp://..., "example.com", "", "https://" -> false
bool isHttpUrl(const char *url);

// Removes trailing '/' characters in place. Safe for nullptr.
void trimTrailingSlash(char *url);

// Returns true when the URL uses TLS.
bool isHttpsUrl(const char *url);

}  // namespace psk
