// =====================================================================
//  tests: AP-mode provisioning and configuration verification
// =====================================================================
#include "framework.h"
#include "harness.h"

using namespace psk;
using namespace psk::sim;

namespace {

Settings makeCandidate(const char *ssid, const char *url, const char *devId,
                       const char *token) {
  Settings s;
  strncpy(s.ssid, ssid, sizeof(s.ssid) - 1);
  strncpy(s.password, "wifi-baru-123", sizeof(s.password) - 1);
  strncpy(s.serverUrl, url, sizeof(s.serverUrl) - 1);
  strncpy(s.deviceId, devId, sizeof(s.deviceId) - 1);
  strncpy(s.deviceToken, token, sizeof(s.deviceToken) - 1);
  return s;
}

}  // namespace

TEST_CASE(provisioning_success_persists_and_enters_standby) {
  Device d;
  d.server.deviceId = "DEV-02";
  d.server.deviceToken = "TOKEN-NEW";
  d.boot();
  d.run(4000);
  CHECK(d.app.state() == AppState::AP_MODE);

  d.provisioning.submit(makeCandidate("SekolahBaru", "https://api.presensiku.id",
                                      "DEV-02", "TOKEN-NEW"));
  // Verification is non-blocking: connect -> settle 500 ms -> health.
  const bool ok = d.runUntil([&] { return d.provisioning.results >= 1; }, 30000) < 30000;
  CHECK(ok);
  d.run(500);  // let goOnline() settle into STANDBY

  CHECK(d.store.hasRecord);
  CHECK_STR(std::string(d.store.settings.ssid), std::string("SekolahBaru"));
  CHECK_STR(std::string(d.store.settings.deviceId), std::string("DEV-02"));
  CHECK(d.app.state() == AppState::STANDBY);
  CHECK(d.provisioning.results >= 1);
  CHECK(d.provisioning.lastOk);
}

TEST_CASE(provisioning_server_rejects_identity_keeps_old_config) {
  Device d;
  // Old, working configuration already in NVS.
  d.server.deviceId = "DEV-01";
  d.server.deviceToken = "TOKEN-ABCDEF";
  d.provision();
  CHECK(d.bootToStandby());

  // Force back to provisioning by dropping the link.
  d.server.online = false;
  d.wifi.dropLink();
  d.run(25000);
  CHECK(d.provisioning.started);

  // A wrong token must NOT replace the stored config.
  d.server.online = true;
  d.wifi.restoreLink();
  d.provisioning.submit(makeCandidate("SekolahBaru", "https://api.presensiku.id",
                                      "DEV-01", "WRONG-TOKEN"));
  // Run just enough for the verification attempt to complete.
  d.run(40000);

  CHECK(d.provisioning.results >= 1);
  CHECK(!d.provisioning.lastOk);
  CHECK_STR(std::string(d.store.settings.deviceToken),
            std::string("TOKEN-ABCDEF"));  // untouched
  CHECK_STR(std::string(d.store.settings.ssid), std::string("SekolahNet"));
}

TEST_CASE(provisioning_with_unreachable_wifi_keeps_old_config) {
  Device d;
  d.server.deviceId = "DEV-01";
  d.server.deviceToken = "TOKEN-ABCDEF";
  d.provision();
  CHECK(d.bootToStandby());

  d.server.online = false;
  d.wifi.dropLink();
  d.run(25000);
  CHECK(d.provisioning.started);

  // Wi-Fi itself refuses: verification must fail, old config retained.
  d.wifi.reachable = false;
  d.provisioning.submit(makeCandidate("TidakAda", "https://api.presensiku.id",
                                      "DEV-01", "TOKEN-ABCDEF"));
  d.run(60000);
  CHECK(d.provisioning.results >= 1);
  CHECK(!d.provisioning.lastOk);
  CHECK_STR(std::string(d.store.settings.ssid), std::string("SekolahNet"));
}

TEST_CASE(provisioning_rejects_invalid_server_url) {
  Device d;
  d.boot();
  d.run(4000);
  CHECK(d.app.state() == AppState::AP_MODE);

  d.provisioning.submit(makeCandidate("Sekolah", "ftp://bukan-http", "DEV-09",
                                      "TOKEN-9"));
  d.run(2000);
  CHECK(d.provisioning.results >= 1);
  CHECK(!d.provisioning.lastOk);
  CHECK(d.app.state() == AppState::AP_MODE);
}

TEST_CASE(ap_mode_lcd_shows_ssid_and_portal_address) {
  Device d;
  d.boot();
  d.run(4000);
  const std::string screen = d.displayHw.screen();
  CHECK_CONTAINS(screen, "KONFIGURASI");
  CHECK_CONTAINS(screen, "Presensiku-1A2B");
  CHECK_CONTAINS(screen, "192.168.4.1");
  // The AP password is shown to the person provisioning the device so
  // they can join the protected setup network.
  CHECK_CONTAINS(screen, "Pass:");
}
