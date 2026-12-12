// =====================================================================
//  tests: attendance transactions against the simulated backend
// =====================================================================
#include <set>
#include <string>

#include "framework.h"
#include "harness.h"

using namespace psk;
using namespace psk::sim;

namespace {

void setupDevice(Device &d) {
  d.server.deviceId = "DEV-01";
  d.server.deviceToken = "TOKEN-ABCDEF";
  d.server.cards["DEAD0001"] = FakeCard{"Budi Santoso", true, false};
  d.server.cards["DEAD0002"] = FakeCard{"Siti Aminah", false, false};
  d.server.cards["DEAD0003"] = FakeCard{"Agus Setiawan", true, true};
  d.provision();
}

// Scans one card and waits for the result screen to appear.
bool tapCard(Device &d, const char *uidHex) {
  d.presentCard(uidHex);
  const bool reached = d.runUntil(
      [&] {
        return d.app.state() == AppState::ATTENDANCE_RESULT ||
               d.app.state() == AppState::RECONNECT;
      },
      10000) < 10000;
  return reached && d.app.state() == AppState::ATTENDANCE_RESULT;
}

}  // namespace

TEST_CASE(valid_card_records_attendance_and_shows_member_name) {
  Device d;
  setupDevice(d);
  CHECK(d.bootToStandby());

  CHECK(tapCard(d, "DEAD0001"));
  CHECK_EQ(d.server.attendedUids.size(), 1u);
  CHECK_STR(d.server.attendedUids[0], std::string("DEAD0001"));
  CHECK_CONTAINS(d.displayHw.screen(), "BERHASIL");
  CHECK_CONTAINS(d.displayHw.screen(), "Budi Santoso");
  // Buzzer sounded a single beep for success.
  CHECK(d.buzzerHw.beeps >= 1);
  // Returns to standby after the result screen.
  d.run(5000);
  CHECK(d.app.state() == AppState::STANDBY);
  CHECK_CONTAINS(d.displayHw.screen(), "Tempelkan kartu");
}

TEST_CASE(unknown_card_is_rejected_and_not_recorded) {
  Device d;
  setupDevice(d);
  CHECK(d.bootToStandby());
  CHECK(tapCard(d, "FFFFFFFF"));
  CHECK_EQ(d.server.attendedUids.size(), 0u);
  CHECK_CONTAINS(d.displayHw.screen(), "TIDAK DIKENAL");
  // Rejection = two beeps (Rejected pattern has 2 on-segments); give the
  // non-blocking player time to finish the pattern.
  d.run(600);
  CHECK_EQ(d.buzzerHw.beeps, 2);
}

TEST_CASE(inactive_member_is_rejected) {
  Device d;
  setupDevice(d);
  CHECK(d.bootToStandby());
  CHECK(tapCard(d, "DEAD0002"));
  CHECK_EQ(d.server.attendedUids.size(), 0u);
  CHECK_CONTAINS(d.displayHw.screen(), "TIDAK AKTIF");
}

TEST_CASE(duplicate_tap_same_day_is_reported) {
  Device d;
  setupDevice(d);
  CHECK(d.bootToStandby());
  CHECK(tapCard(d, "DEAD0001"));
  d.run(5000);  // back to standby, card removed
  d.removeCard();
  d.run(1000);
  // Server already marked the card as checked-in.
  CHECK(tapCard(d, "DEAD0001"));
  CHECK_CONTAINS(d.displayHw.screen(), "SUDAH ABSEN");
  CHECK_EQ(d.server.attendedUids.size(), 1u);
}

TEST_CASE(card_held_on_reader_does_not_retrigger) {
  Device d;
  setupDevice(d);
  CHECK(d.bootToStandby());
  d.presentCard("DEAD0001");
  d.run(9000);
  // Exactly one scan for a card that never leaves the reader.
  CHECK_EQ((int)d.server.scanCalls, 1);
  CHECK_EQ(d.server.attendedUids.size(), 1u);
}

TEST_CASE(timeout_retry_reuses_transaction_id_and_never_double_records) {
  Device d;
  setupDevice(d);
  CHECK(d.bootToStandby());

  // Server swallows the first request but processes the retry.
  d.server.forceTimeout = 1;
  d.presentCard("DEAD0001");
  d.runUntil([&] { return d.app.state() == AppState::ATTENDANCE_RESULT; }, 15000);
  d.run(6000);

  // The scan still succeeded on retry, and only one record exists.
  CHECK_EQ((int)d.server.scanCalls, 2);
  CHECK_EQ(d.server.attendedUids.size(), 1u);
  // Transaction ids were reused (no double insert despite 2 calls).
  CHECK_EQ((int)d.server.duplicateTxHits, 0);
}

TEST_CASE(two_timeouts_give_unknown_and_do_not_record_locally) {
  Device d;
  setupDevice(d);
  CHECK(d.bootToStandby());

  d.server.forceTimeout = 2;
  d.presentCard("DEAD0001");
  d.runUntil([&] { return d.app.state() == AppState::ATTENDANCE_RESULT; }, 15000);
  CHECK_CONTAINS(d.displayHw.screen(), "TIDAK ADA JAWABAN");
  CHECK_EQ(d.server.attendedUids.size(), 0u);
  // The device must leave STANDBY once the result screen expires because
  // the link just proved unhealthy. (Here the fake server is healthy
  // again immediately, so it recovers on the very next probe - the
  // important part is that it did NOT simply return to standby without
  // re-verifying.)
  bool leftStandby = false;
  const uint32_t start = d.now;
  while ((uint32_t)(d.now - start) < 8000) {
    d.run(10);
    if (d.app.state() == AppState::RECONNECT) {
      leftStandby = true;
      break;
    }
  }
  CHECK_MSG(leftStandby, "device re-verified the link after an unknown result");
}

TEST_CASE(server_500_never_counts_as_success) {
  Device d;
  setupDevice(d);
  CHECK(d.bootToStandby());

  d.server.force500 = 1;
  d.presentCard("DEAD0001");
  d.runUntil([&] { return d.app.state() == AppState::ATTENDANCE_RESULT; }, 15000);
  CHECK_CONTAINS(d.displayHw.screen(), "GAGAL");
  CHECK_EQ(d.server.attendedUids.size(), 0u);
}

TEST_CASE(http_200_with_success_false_never_counts_as_success) {
  Device d;
  setupDevice(d);
  CHECK(d.bootToStandby());
  // Card with success=false but HTTP 200: ALREADY_CHECKED_IN above.
  d.server.cards["DEAD0004"] = FakeCard{"Rina", true, true};
  const bool result = tapCard(d, "DEAD0004");
  CHECK(result);
  CHECK_CONTAINS(d.displayHw.screen(), "SUDAH ABSEN");
  CHECK_EQ(d.server.attendedUids.size(), 0u);
}

TEST_CASE(scan_refused_after_link_is_lost_while_standby) {
  Device d;
  setupDevice(d);
  CHECK(d.bootToStandby());

  // Kill the whole link; the state machine must leave standby.
  d.server.online = false;
  d.wifi.dropLink();
  d.run(5000);
  CHECK(d.app.state() == AppState::RECONNECT);

  // Now a card arrives. No scan may be attempted and nothing recorded.
  const int scansBefore = d.server.scanCalls;
  d.presentCard("DEAD0001");
  d.run(10000);
  CHECK_EQ((int)d.server.scanCalls, scansBefore);
  CHECK_EQ(d.server.attendedUids.size(), 0u);
  CHECK(d.app.state() != AppState::ATTENDANCE_RESULT);
}

TEST_CASE(recovery_after_link_returns_begins_accepting_cards_again) {
  Device d;
  setupDevice(d);
  CHECK(d.bootToStandby());

  d.server.online = false;
  d.wifi.dropLink();
  d.run(25000);
  CHECK(d.app.state() == AppState::RECONNECT);
  d.removeCard();

  // Bring everything back.
  d.server.online = true;
  d.wifi.restoreLink();
  const bool recovered = d.runUntil(
      [&] { return d.app.state() == AppState::STANDBY; }, 120000) < 120000;
  CHECK(recovered);
  CHECK(d.app.serverOnline(d.now));
  // Green online again.
  d.run(300);
  CHECK_EQ((int)d.ledHw.green, 255);
  CHECK_EQ((int)d.ledHw.red, 0);

  // Attendance works again.
  d.removeCard();
  d.run(1000);
  CHECK(tapCard(d, "DEAD0001"));
  CHECK_EQ(d.server.attendedUids.size(), 1u);
}

TEST_CASE(five_minutes_without_connection_enters_ap_mode) {
  Device d;
  setupDevice(d);
  CHECK(d.bootToStandby());

  d.server.online = false;
  d.wifi.dropLink();
  d.run(25000);
  CHECK(d.app.state() == AppState::RECONNECT);
  CHECK(d.provisioning.started);  // AP+STA during reconnect

  // Past the 5-minute window it must fall back to AP mode...
  d.run(320000);
  CHECK(d.app.state() == AppState::AP_MODE);
  // ...and keep retrying the stored configuration in the background.
  d.server.online = true;
  d.wifi.restoreLink();
  const bool back = d.runUntil([&] { return d.app.state() == AppState::STANDBY; },
                               240000) < 240000;
  CHECK(back);
}

TEST_CASE(health_timeout_past_180s_marks_device_offline) {
  Device d;
  setupDevice(d);
  CHECK(d.bootToStandby());
  CHECK(d.app.serverOnline(d.now));

  // Silence the server but keep "Wi-Fi" up: the supervisor must still
  // declare offline after 180 s of no successful communication.
  d.server.online = false;
  d.run(150000);
  CHECK(d.app.state() == AppState::STANDBY);  // still within grace
  d.run(60000);                                // now > 180 s
  CHECK(d.app.state() == AppState::RECONNECT);
  CHECK(!d.app.serverOnline(d.now));
}

TEST_CASE(reconnect_probes_are_rate_limited_not_per_tick) {
  Device d;
  setupDevice(d);
  CHECK(d.bootToStandby());

  // Wi-Fi stays associated the whole time; only the VPS stops answering.
  // Per spec the device stays "online" until 180 s pass with no
  // successful server communication, so wait out that budget.
  d.server.online = false;
  d.run(200000);
  CHECK(d.app.state() == AppState::RECONNECT);
  CHECK((int)d.api.stats().failures > 0);

  // Count outbound API attempts over the next 2 minutes. With a 15 s
  // probe interval that is ~8; a per-tick retry would be thousands.
  // ApiClient::stats() is used because an unreachable host never reaches
  // the fake's endpoint handlers.
  const uint32_t before = d.api.stats().requests;
  d.run(120000);
  const uint32_t probes = d.api.stats().requests - before;
  CHECK_MSG(probes <= 12, "probes=" + std::to_string(probes));
  CHECK_MSG(probes >= 2, "probes=" + std::to_string(probes));
}

TEST_CASE(reconnect_keeps_showing_trouble_screen) {
  Device d;
  setupDevice(d);
  CHECK(d.bootToStandby());
  d.server.online = false;
  d.wifi.dropLink();
  d.run(30000);
  CHECK(d.app.state() == AppState::RECONNECT);
  // Background STA retries must not replace the troubleshooting screen
  // with a "connecting" screen.
  for (int i = 0; i < 20; ++i) {
    d.run(1000);
    CHECK_CONTAINS(d.displayHw.screen(), "KONEKSI");
  }
}
