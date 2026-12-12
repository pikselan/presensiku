// =====================================================================
//  tests: boot sequence, LED semantics, standby behaviour
// =====================================================================
#include "framework.h"
#include "harness.h"

using namespace psk;
using namespace psk::sim;

TEST_CASE(boot_reaches_standby_when_configured_and_server_ok) {
  Device d;
  d.provision();
  d.server.deviceId = "DEV-01";
  d.server.deviceToken = "TOKEN-ABCDEF";
  CHECK(d.bootToStandby());
  CHECK(d.app.state() == AppState::STANDBY);
  CHECK(d.server.healthCalls >= 1);
  // Green solid, red off in standby.
  d.run(200);
  CHECK_EQ((int)d.ledHw.green, 255);
  CHECK_EQ((int)d.ledHw.red, 0);
}

TEST_CASE(standby_lcd_shows_name_status_time_and_instruction) {
  Device d;
  d.provision();
  CHECK(d.bootToStandby());
  d.run(1200);  // let the once-per-second redraw happen
  const std::string screen = d.displayHw.screen();
  CHECK_CONTAINS(screen, "Gerbang Utama");  // device name from health
  CHECK_CONTAINS(screen, "ONLINE");
  CHECK_CONTAINS(screen, "2025-12-11");     // date derived from server time
  CHECK_CONTAINS(screen, "Tempelkan kartu");
  // The LCD is 20x4 exactly.
  CHECK_EQ((int)d.displayHw.row(0).size(), 20);
}

TEST_CASE(wifi_connected_but_server_down_never_enters_standby) {
  Device d;
  d.provision();
  d.server.online = false;
  d.boot();
  d.run(30000);
  CHECK(d.app.state() != AppState::STANDBY);
  // Must be troubleshooting (reconnect), not silently "online".
  CHECK(d.app.state() == AppState::RECONNECT);
  CHECK(!d.app.serverOnline(d.now));
  CHECK_CONTAINS(d.displayHw.screen(), "KONEKSI");
}

TEST_CASE(boot_without_config_enters_ap_mode) {
  Device d;
  d.boot();
  d.run(5000);
  CHECK(d.app.state() == AppState::AP_MODE);
  CHECK(d.provisioning.started);
  CHECK_CONTAINS(d.displayHw.screen(), "KONFIGURASI");
  // AP SSID is derived from the chip id.
  CHECK_CONTAINS(d.provisioning.ssid, "1A2B");
}

TEST_CASE(factory_fresh_device_generates_protected_ap_password) {
  Device d;
  d.boot();
  d.run(3000);
  CHECK(d.store.hasRecord);
  CHECK(strlen(d.store.settings.apPassword) >= 10);
  // Password is persisted, so a reboot keeps printing the same one.
  const std::string first = d.store.settings.apPassword;
  Device d2;
  d2.store = d.store;
  d2.boot();
  d2.run(3000);
  CHECK_STR(std::string(d2.settings.apPassword), first);
}

TEST_CASE(rfid_init_failure_reaches_error_state_and_reboots) {
  Device d;
  d.provision();
  d.rfid.initOk = false;
  d.boot();
  d.run(9000);
  CHECK(d.app.state() == AppState::ERROR);
  CHECK_CONTAINS(d.displayHw.screen(), "RFID");
  // After 5 s in ERROR the platform is asked to restart.
  CHECK(d.platform.restarts >= 1);
}

TEST_CASE(led_boot_is_slow_blink_not_solid) {
  Device d;
  d.boot();
  d.server.online = false;
  // Slow blink: red toggles roughly every second, and green is always off.
  bool sawRedOn = false;
  bool sawRedOff = false;
  for (int i = 0; i < 400; ++i) {  // 4 s
    d.run(10);
    if (d.ledHw.red > 0) sawRedOn = true;
    if (d.ledHw.red == 0) sawRedOff = true;
    CHECK_EQ((int)d.ledHw.green, 0);
  }
  CHECK(sawRedOn);
  CHECK(sawRedOff);
}
