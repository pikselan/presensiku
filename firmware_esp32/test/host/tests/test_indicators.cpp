// =====================================================================
//  tests: LED patterns, buzzer patterns, non-blocking behaviour
// =====================================================================
#include "app/buzzer_manager.h"
#include "app/led_manager.h"
#include "framework.h"
#include "harness.h"

using namespace psk;
using namespace psk::sim;

namespace {

// Replays a pattern through the manager and returns the on/off timeline.
struct BuzzerTrace {
  std::vector<std::pair<uint32_t, bool>> edges;  // (time, state)
};

BuzzerTrace tracePattern(BuzzerPattern pattern) {
  FakeBuzzer hw;
  BuzzerManager mgr(hw);
  mgr.begin();
  BuzzerTrace trace;
  bool last = false;
  uint32_t now = 0;
  mgr.play(pattern, now);
  for (int i = 0; i < 4000 && mgr.busy(); ++i) {
    now += 5;
    mgr.update(now);
    if (hw.state != last) {
      trace.edges.push_back({now, hw.state});
      last = hw.state;
    }
  }
  return trace;
}

int countOnEdges(const BuzzerTrace &t) {
  int n = 0;
  for (const auto &e : t.edges)
    if (e.second) ++n;
  return n;
}

}  // namespace

TEST_CASE(buzzer_boot_ok_pattern_has_two_beeps_and_ends_silent) {
  const BuzzerTrace t = tracePattern(BuzzerPattern::BootOk);
  CHECK_EQ(countOnEdges(t), 2);
  CHECK(!t.edges.empty() && t.edges.back().second == false);  // ends off
}

TEST_CASE(buzzer_attendance_ok_is_a_single_beep) {
  const BuzzerTrace t = tracePattern(BuzzerPattern::AttendanceOk);
  CHECK_EQ(countOnEdges(t), 1);
  CHECK(t.edges.back().second == false);
}

TEST_CASE(buzzer_rejected_is_two_beeps) {
  const BuzzerTrace t = tracePattern(BuzzerPattern::Rejected);
  CHECK_EQ(countOnEdges(t), 2);
}

TEST_CASE(buzzer_connection_lost_is_distinct_from_rejected) {
  const BuzzerTrace lost = tracePattern(BuzzerPattern::ConnectionLost);
  const BuzzerTrace rejected = tracePattern(BuzzerPattern::Rejected);
  CHECK(lost.edges.size() != rejected.edges.size());
  CHECK(countOnEdges(lost) >= 2);
  // Longer total duration than the two-beep rejection.
  CHECK(lost.edges.back().first > rejected.edges.back().first);
}

TEST_CASE(buzzer_never_blocks_the_loop) {
  FakeBuzzer hw;
  BuzzerManager mgr(hw);
  mgr.begin();
  mgr.play(BuzzerPattern::ConnectionLost, 0);
  // progress advances only when update() is called -> non-blocking.
  mgr.update(50);
  CHECK(mgr.busy());
  mgr.update(60000);  // jump past the end
  CHECK(!mgr.busy());
  CHECK(!hw.state);
}

TEST_CASE(led_online_is_green_solid_red_off) {
  FakeLed hw;
  LedManager mgr(hw);
  mgr.begin(0);
  mgr.setMode(LedMode::Online, 0);
  for (uint32_t t = 0; t < 5000; t += 50) {
    mgr.update(t);
    CHECK_EQ((int)hw.green, 255);
    CHECK_EQ((int)hw.red, 0);
  }
}

TEST_CASE(led_offline_blinks_fast_and_green_off) {
  FakeLed hw;
  LedManager mgr(hw);
  mgr.begin(0);
  mgr.setMode(LedMode::Offline, 0);
  int transitions = 0;
  uint8_t last = 0;
  for (uint32_t t = 0; t < 2000; t += 10) {
    mgr.update(t);
    CHECK_EQ((int)hw.green, 0);
    if (hw.red != last) ++transitions;
    last = hw.red;
  }
  // Fast blink (200 ms period) => many transitions in 2 s, not two.
  CHECK(transitions >= 8);
}

TEST_CASE(led_slow_blink_is_slower_than_fast_blink) {
  auto countTransitions = [](LedMode mode) {
    FakeLed hw;
    LedManager mgr(hw);
    mgr.begin(0);
    mgr.setMode(mode, 0);
    int transitions = 0;
    uint8_t last = 0;
    for (uint32_t t = 0; t < 4000; t += 10) {
      mgr.update(t);
      if (hw.red != last) ++transitions;
      last = hw.red;
    }
    return transitions;
  };
  const int slow = countTransitions(LedMode::Boot);
  const int fast = countTransitions(LedMode::Offline);
  CHECK(slow >= 2);
  CHECK(fast > slow * 2);
}

TEST_CASE(led_success_flash_overrides_then_restores_online) {
  FakeLed hw;
  LedManager mgr(hw);
  mgr.begin(0);
  mgr.setMode(LedMode::Online, 0);
  mgr.update(10);
  CHECK_EQ((int)hw.green, 255);

  mgr.flash(LedMode::SuccessFlash, 500, 10);
  mgr.update(100);
  CHECK_EQ((int)hw.green, 255);
  CHECK_EQ((int)hw.red, 0);
  mgr.update(600);
  CHECK_EQ((int)hw.green, 255);  // restored
}

TEST_CASE(led_error_flash_turns_red_then_goes_back_online) {
  FakeLed hw;
  LedManager mgr(hw);
  mgr.begin(0);
  mgr.setMode(LedMode::Online, 0);
  mgr.update(10);
  mgr.flash(LedMode::ErrorFlash, 300, 10);
  mgr.update(100);
  CHECK_EQ((int)hw.red, 255);
  CHECK_EQ((int)hw.green, 0);
  mgr.update(400);
  CHECK_EQ((int)hw.green, 255);
}

TEST_CASE(led_config_mode_blinks_red_green_off) {
  FakeLed hw;
  LedManager mgr(hw);
  mgr.begin(0);
  mgr.setMode(LedMode::ConfigAp, 0);
  bool sawOn = false, sawOff = false;
  for (uint32_t t = 0; t < 3000; t += 10) {
    mgr.update(t);
    CHECK_EQ((int)hw.green, 0);
    if (hw.red) sawOn = true;
    else sawOff = true;
  }
  CHECK(sawOn && sawOff);
}

TEST_CASE(attendance_in_flight_keeps_previous_status_colors) {
  FakeLed hw;
  LedManager mgr(hw);
  mgr.begin(0);
  mgr.setMode(LedMode::Online, 0);
  mgr.update(10);
  CHECK_EQ((int)hw.green, 255);
  // Switching to Busy must not change the outputs.
  mgr.setMode(LedMode::Busy, 20);
  mgr.update(30);
  CHECK_EQ((int)hw.green, 255);
  CHECK_EQ((int)hw.red, 0);
}

TEST_CASE(display_only_writes_changed_lines) {
  FakeDisplay hw;
  DisplayManager dm(hw);
  dm.begin();
  dm.showStandby("Gerbang", "12:00:00", true);
  dm.flush();
  const int firstWrites = hw.writes;
  CHECK_EQ(firstWrites, 4);
  // Same content again: zero I2C writes.
  dm.showStandby("Gerbang", "12:00:00", true);
  dm.flush();
  CHECK_EQ(hw.writes, firstWrites);
  // Only the clock line changes.
  dm.showStandby("Gerbang", "12:00:01", true);
  dm.flush();
  CHECK_EQ(hw.writes, firstWrites + 1);
}

TEST_CASE(display_lines_never_exceed_twenty_columns) {
  FakeDisplay hw;
  DisplayManager dm(hw);
  dm.begin();
  dm.showStandby("Nama Perangkat Yang Sangat Panjang Sekali", "2025-12-11 23:59:59",
                 true);
  dm.flush();
  for (int i = 0; i < 4; ++i) CHECK(hw.row(i).size() <= 20);
  CHECK_CONTAINS(hw.screen(), "2025-12-11");
}

TEST_CASE(every_result_screen_fits_the_panel) {
  // Each possible server outcome must render without losing words: the
  // 20x4 panel cannot show more than 20 columns, and a truncated word is
  // a real usability bug at the gate.
  FakeDisplay hw;
  DisplayManager dm(hw);
  dm.begin();

  struct Case {
    ScanStatus status;
    const char *mustContain;
  };
  const Case cases[] = {
      {ScanStatus::Success, "BERHASIL"},
      {ScanStatus::UnknownCard, "TIDAK DIKENAL"},
      {ScanStatus::MemberInactive, "TIDAK AKTIF"},
      {ScanStatus::AlreadyCheckedIn, "SUDAH ABSEN"},
      {ScanStatus::AlreadyCheckedOut, "SUDAH ABSEN"},
      {ScanStatus::Rejected, "DITOLAK"},
      {ScanStatus::RateLimited, "TERLALU CEPAT"},
      {ScanStatus::InvalidDevice, "DITOLAK"},
      {ScanStatus::DeviceInactive, "DITOLAK"},
      {ScanStatus::Timeout, "TIDAK ADA JAWABAN"},
      {ScanStatus::Offline, "TIDAK ADA KONEKSI"},
      {ScanStatus::ServerError, "GAGAL"},
      {ScanStatus::ProtocolError, "GAGAL"},
  };

  for (const auto &c : cases) {
    ScanResult r{};
    r.status = c.status;
    r.kind = KindCheckIn;
    strncpy(r.memberName, "Budi Santoso Wijaya Kusuma", sizeof(r.memberName) - 1);
    strncpy(r.message, "Pesan server yang sangat panjang sekali melebihi panel",
            sizeof(r.message) - 1);
    r.serverEpoch = 1704067200;
    dm.showResult(r);
    dm.flush();
    for (int row = 0; row < 4; ++row) {
      CHECK_EQ((int)hw.row(row).size(), 20);  // exactly padded, never longer
    }
    CHECK_MSG(hw.contains(c.mustContain),
              std::string("status screen missing ") + c.mustContain);
  }
}

TEST_CASE(connection_trouble_screen_fits_and_shows_countdown) {
  FakeDisplay hw;
  DisplayManager dm(hw);
  dm.begin();
  dm.showConnectionTrouble("Server tak terjangkau", 3, 240);
  dm.flush();
  for (int row = 0; row < 4; ++row) CHECK_EQ((int)hw.row(row).size(), 20);
  CHECK_CONTAINS(hw.screen(), "KONEKSI");
  CHECK_CONTAINS(hw.screen(), "240");
}
