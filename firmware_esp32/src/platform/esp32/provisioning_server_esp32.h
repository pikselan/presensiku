// =====================================================================
//  provisioning_server_esp32.h - captive portal configuration page
// =====================================================================
//  Serves a small responsive form on the SoftAP:
//      GET  /            -> configuration form
//      POST /save        -> validate & hand to the app for verification
//      GET  /status      -> JSON polling endpoint for the browser
//      GET  /*           -> captive-portal redirect (Android/iOS/Windows)
//
//  Security:
//   * The AP is WPA2-PSK with a per-device password (config.h / NVS).
//   * There is no "open" fallback.
//   * Basic auth is NOT used (HTTP on a WPA2 AP is already authenticated
//     at the link layer, and adding a second weak secret helps little);
//     instead every request is restricted to AP clients and rate
//     limited with a lockout after repeated bad submissions.
//   * Submitted secrets are never echoed back to the browser and are
//     never logged.
// =====================================================================
#pragma once

#include <DNSServer.h>
#include <WebServer.h>

#include <cstdint>

#include "app/app.h"

namespace psk {

class ProvisioningServerEsp32 : public ProvisioningServer {
 public:
  ProvisioningServerEsp32();

  bool begin(const char *apSsid, const char *apPassword) override;
  void end() override;
  bool active() const override;
  void handle() override;
  bool takePendingSubmission(Settings &out) override;
  void setVerificationResult(bool ok, const char *message) override;
  bool lockedOut() const override;
  const char *apIp() const override;

 private:
  void handleRoot();
  void handleSave();
  void handleStatus();
  void handleNotFound();
  void handleCaptivePortal();
  bool clientAllowed();
  static bool validSsid(const String &s);
  static bool validUrl(const String &s);

  WebServer server_{80};
  DNSServer dns_;
  bool active_ = false;

  // Pending submission (handed over exactly once)
  bool hasPending_ = false;
  Settings pending_{};

  // Verification feedback for the /status poll
  uint8_t resultState_ = 0;  // 0 = pending, 1 = ok, 2 = failed
  char resultMessage_[160] = {};

  // Lockout bookkeeping for abusive clients
  uint8_t badAttempts_ = 0;
  uint32_t lockoutUntil_ = 0;

  char apIp_[16] = "192.168.4.1";
  char apSsid_[40] = {};
};

}  // namespace psk
