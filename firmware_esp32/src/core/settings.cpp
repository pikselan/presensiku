// =====================================================================
//  settings.cpp
// =====================================================================
#include "core/settings.h"

#include <cstring>

namespace psk {

Settings::Settings() {
  ssid[0] = '\0';
  password[0] = '\0';
  serverUrl[0] = '\0';
  deviceId[0] = '\0';
  deviceToken[0] = '\0';
  apPassword[0] = '\0';
}

bool Settings::hasWifiAndServer() const {
  return ssid[0] != '\0' && serverUrl[0] != '\0' && deviceId[0] != '\0' &&
         deviceToken[0] != '\0';
}

bool Settings::hasIdentity() const {
  return deviceId[0] != '\0' && deviceToken[0] != '\0';
}

bool Settings::equals(const Settings &other) const {
  return strcmp(ssid, other.ssid) == 0 && strcmp(password, other.password) == 0 &&
         strcmp(serverUrl, other.serverUrl) == 0 &&
         strcmp(deviceId, other.deviceId) == 0 &&
         strcmp(deviceToken, other.deviceToken) == 0 &&
         strcmp(apPassword, other.apPassword) == 0;
}

void Settings::clearCredentials() {
  ssid[0] = '\0';
  password[0] = '\0';
  serverUrl[0] = '\0';
  deviceId[0] = '\0';
  deviceToken[0] = '\0';
}

}  // namespace psk
