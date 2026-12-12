// =====================================================================
//  settings_store_nvs.h - Settings persisted in the ESP32 NVS
// =====================================================================
//  Uses the Arduino Preferences wrapper (namespace "presensiku").
//  Credentials are never compiled into the binary; a factory-fresh
//  device starts with an empty record and goes straight to AP mode.
// =====================================================================
#pragma once

#include <Preferences.h>

#include "core/settings.h"

namespace psk {

class SettingsStoreNvs : public SettingsStore {
 public:
  SettingsStoreNvs() : prefs_() {}

  bool load(Settings &out) override;
  bool save(const Settings &in) override;
  bool exists() override;
  void erase() override;

 private:
  Preferences prefs_;
  bool open(bool readOnly);
  void close();
};

}  // namespace psk
