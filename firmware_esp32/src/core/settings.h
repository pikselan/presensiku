// =====================================================================
//  settings.h - runtime configuration stored in NVS
// =====================================================================
#pragma once

#include <cstddef>
#include <cstdint>

namespace psk {

// Bounds chosen to keep NVS entries small and dialogs sane.
constexpr size_t kSsidMax = 32;
constexpr size_t kPasswordMax = 64;
constexpr size_t kUrlMax = 128;
constexpr size_t kDeviceIdMax = 40;
constexpr size_t kTokenMax = 96;

struct Settings {
  char ssid[kSsidMax + 1];
  char password[kPasswordMax + 1];
  char serverUrl[kUrlMax + 1];
  char deviceId[kDeviceIdMax + 1];
  char deviceToken[kTokenMax + 1];
  char apPassword[kPasswordMax + 1];

  Settings();
  bool hasWifiAndServer() const;
  bool hasIdentity() const;
  bool equals(const Settings &other) const;
  // Wipe credentials but keep AP password so provisioning stays protected.
  void clearCredentials();
};

// Persistence abstraction. ESP32 implementation uses Preferences/NVS;
// host tests use an in-memory store.
class SettingsStore {
 public:
  virtual ~SettingsStore() = default;
  virtual bool load(Settings &out) = 0;
  virtual bool save(const Settings &in) = 0;
  // True when at least one credential record exists in storage.
  virtual bool exists() = 0;
  virtual void erase() = 0;
};

}  // namespace psk
