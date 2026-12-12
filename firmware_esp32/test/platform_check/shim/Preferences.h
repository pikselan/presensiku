// =====================================================================
//  test/platform_check/shim/Preferences.h - signature-only shim
// =====================================================================
#pragma once

#include "Arduino.h"

class Preferences {
 public:
  bool begin(const char *name, bool readOnly = false, const char *partition = nullptr);
  void end();
  bool clear();
  bool isKey(const char *key);
  size_t putString(const char *key, const String &value);
  size_t putString(const char *key, const char *value);
  String getString(const char *key, const String &defaultValue = String());
  size_t putUInt(const char *key, uint32_t value);
  uint32_t getUInt(const char *key, uint32_t defaultValue = 0);
};
