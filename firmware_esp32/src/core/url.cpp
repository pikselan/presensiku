// =====================================================================
//  url.cpp
// =====================================================================
#include "core/url.h"

#include <cstring>

namespace psk {

namespace {
bool startsWith(const char *s, const char *prefix) {
  const size_t n = strlen(prefix);
  return strncmp(s, prefix, n) == 0;
}
}  // namespace

bool isHttpsUrl(const char *url) {
  return url != nullptr && startsWith(url, "https://");
}

bool isHttpUrl(const char *url) {
  if (url == nullptr) return false;
  const char *host = nullptr;
  if (startsWith(url, "https://")) {
    host = url + 8;
  } else if (startsWith(url, "http://")) {
    host = url + 7;
  } else {
    return false;
  }
  if (*host == '\0') return false;
  // A host must contain at least one non-delimiter character before any
  // path/port and must not contain whitespace.
  if (*host == '/' || *host == ':') return false;
  for (const char *p = host; *p != '\0'; ++p) {
    if (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') return false;
    if (*p == '/') break;
  }
  return true;
}

void trimTrailingSlash(char *url) {
  if (url == nullptr) return;
  size_t n = strlen(url);
  while (n > 0 && url[n - 1] == '/') {
    url[n - 1] = '\0';
    --n;
  }
}

}  // namespace psk
