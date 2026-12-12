// =====================================================================
//  settings_store_nvs.cpp
// =====================================================================
#include "platform/esp32/settings_store_nvs.h"

#include <cstring>

#include "config.h"
#include "core/log.h"

namespace psk {

namespace {
void readInto(Preferences &p, const char *key, char *dst, size_t dstLen) {
  const String value = p.getString(key, "");
  const size_t n = value.length() < dstLen - 1 ? value.length() : dstLen - 1;
  memcpy(dst, value.c_str(), n);
  dst[n] = '\0';
}
}  // namespace

bool SettingsStoreNvs::open(bool readOnly) {
  return prefs_.begin(NVS_NAMESPACE, readOnly);
}

void SettingsStoreNvs::close() { prefs_.end(); }

bool SettingsStoreNvs::load(Settings &out) {
  if (!open(true)) return false;

  out = Settings();
  readInto(prefs_, NVS_KEY_SSID, out.ssid, sizeof(out.ssid));
  readInto(prefs_, NVS_KEY_PASSWORD, out.password, sizeof(out.password));
  readInto(prefs_, NVS_KEY_SERVER_URL, out.serverUrl, sizeof(out.serverUrl));
  readInto(prefs_, NVS_KEY_DEVICE_ID, out.deviceId, sizeof(out.deviceId));
  readInto(prefs_, NVS_KEY_DEVICE_TOKEN, out.deviceToken, sizeof(out.deviceToken));
  readInto(prefs_, NVS_KEY_AP_PASSWORD, out.apPassword, sizeof(out.apPassword));
  close();

  // Never log the token or password; only presence flags.
  PSK_LOG_INFO("NVS load: ssid=%s url=%s deviceId=%s token=%s",
               out.ssid[0] ? "set" : "-", out.serverUrl[0] ? "set" : "-",
               out.deviceId[0] ? "set" : "-", out.deviceToken[0] ? "set" : "-");
  return out.ssid[0] != '\0';
}

bool SettingsStoreNvs::save(const Settings &in) {
  if (!open(false)) {
    PSK_LOG_ERROR("NVS tidak bisa dibuka untuk tulis");
    return false;
  }
  // Writes are atomic per key; a full erase is deliberately avoided so a
  // power cut mid-save cannot leave the device without any config.
  bool ok = true;
  ok = prefs_.putString(NVS_KEY_SSID, in.ssid) == strlen(in.ssid) && ok;
  ok = prefs_.putString(NVS_KEY_PASSWORD, in.password) == strlen(in.password) && ok;
  ok = prefs_.putString(NVS_KEY_SERVER_URL, in.serverUrl) == strlen(in.serverUrl) && ok;
  ok = prefs_.putString(NVS_KEY_DEVICE_ID, in.deviceId) == strlen(in.deviceId) && ok;
  ok = prefs_.putString(NVS_KEY_DEVICE_TOKEN, in.deviceToken) ==
           strlen(in.deviceToken) &&
       ok;
  ok = prefs_.putString(NVS_KEY_AP_PASSWORD, in.apPassword) ==
           strlen(in.apPassword) &&
       ok;
  close();
  PSK_LOG_INFO("NVS save: %s", ok ? "ok" : "gagal");
  return ok;
}

bool SettingsStoreNvs::exists() {
  if (!open(true)) return false;
  const bool hasKey = prefs_.isKey(NVS_KEY_SSID);
  close();
  return hasKey;
}

void SettingsStoreNvs::erase() {
  if (!open(false)) return;
  prefs_.clear();
  close();
  PSK_LOG_WARN("NVS dikosongkan");
}

}  // namespace psk
