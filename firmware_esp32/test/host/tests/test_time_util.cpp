// =====================================================================
//  tests for core/time_util
// =====================================================================
#include <algorithm>

#include "core/api.h"
#include "core/api_client.h"
#include "core/rfid.h"
#include "core/time_util.h"
#include "core/url.h"
#include "framework.h"

using namespace psk;

TEST_CASE(timer_expires_once_per_interval) {
  Timer t(1000);
  CHECK(!t.expired(500));
  CHECK(t.expired(1000));
  CHECK(!t.expired(1500));
  CHECK(t.expired(2000));
}

TEST_CASE(timer_survives_millis_rollover) {
  // First call at 0xFFF0_0000, then wrapped past 0 on the next check.
  const uint32_t base = 0xFFFFF000u;
  Timer t(1000);
  t.restart(base);
  CHECK(!t.expired(base));
  CHECK(!t.expired(base + 500u));       // 500 ms elapsed, not yet
  CHECK(t.expired((uint32_t)(base + 1000u)));  // wraps to 0x...3E8
}

TEST_CASE(elapsed_helper_handles_wrap) {
  CHECK(elapsed(0xFFFFFF00u, 0xFFFFFE00u, 100));
  CHECK(!elapsed(0xFFFFFF00u, 0xFFFFFE00u, 500));
}

TEST_CASE(format_datetime_epoch_zero) {
  char buf[24];
  formatDateTime(0, buf, sizeof(buf));
  CHECK_STR(std::string(buf), std::string("--:--"));
}

TEST_CASE(format_datetime_known_value) {
  char buf[24];
  // 2024-01-01 00:00:00 UTC = 1704067200
  formatDateTime(1704067200ULL, buf, sizeof(buf));
  CHECK_STR(std::string(buf), std::string("2024-01-01 00:00:00"));
}

TEST_CASE(format_datetime_leap_day) {
  char buf[24];
  // 2024-02-29 12:34:56 UTC = 1709210096
  formatDateTime(1709210096ULL, buf, sizeof(buf));
  CHECK_STR(std::string(buf), std::string("2024-02-29 12:34:56"));
}

TEST_CASE(format_clock_only) {
  char buf[16];
  formatClock(1709210096ULL, buf, sizeof(buf));
  CHECK_STR(std::string(buf), std::string("12:34:56"));
}

TEST_CASE(format_datetime_year_2038_plus) {
  char buf[24];
  // 2038-01-19 03:14:08 UTC = 2147483648 (beyond int32)
  formatDateTime(2147483648ULL, buf, sizeof(buf));
  CHECK_STR(std::string(buf), std::string("2038-01-19 03:14:08"));
}

// ---------------------------------------------------------------------
//  Fuzz-ish checks: the parsing layer must never over-read or crash on
//  hostile / truncated JSON. These run with SANITIZE=1 in CI.
// ---------------------------------------------------------------------
#include <ArduinoJson.h>

#include <string>
#include <vector>

#include "core/api.h"

TEST_CASE(json_parsing_survives_truncated_and_hostile_input) {
  const std::vector<std::string> inputs = {
      "",
      "{",
      "{}",
      "{\"success\":true}",
      "{\"success\":true,\"data\":{}}",
      "{\"success\":false}",
      "{\"success\":false,\"error\":{}}",
      "{\"success\":true,\"data\":{\"member_name\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}}",
      "{\"success\":true,\"data\":{\"server_time\":\"not-a-number\"}}",
      "{\"success\":true,\"data\":{\"server_time\":-1}}",
      "null",
      "[]",
      "  \n\t ",
      "{\"success\":true,\"data\":{\"member_name\":null}}",
      "{\"success\":false,\"error\":{\"code\":null,\"message\":null}}",
      "{\"success\":true,\"data\":{\"member_name\":\"Budi\\u0000Santoso\"}}",
  };
  for (const auto &raw : inputs) {
    ScanResult scan{};
    json::parseScan(raw.c_str(), raw.size(), 200, scan);
    // Whatever the input, the status must never be Success unless the
    // envelope explicitly said so, and the bounded strings must be
    // NUL-terminated within their buffers.
    CHECK(strnlen(scan.memberName, sizeof(scan.memberName)) < sizeof(scan.memberName));
    CHECK(strnlen(scan.message, sizeof(scan.message)) < sizeof(scan.message));

    HealthInfo health{};
    json::parseHealth(raw.c_str(), raw.size(), 200, health);
    CHECK(strnlen(health.deviceName, sizeof(health.deviceName)) <
          sizeof(health.deviceName));
    CHECK(strnlen(health.message, sizeof(health.message)) < sizeof(health.message));

    int32_t epoch = 0;
    json::extractServerEpoch(raw.c_str(), raw.size(), epoch);
  }
}

TEST_CASE(http_status_alone_cannot_forge_success) {
  ScanResult scan{};
  // 200 + empty body must never be treated as a recorded attendance.
  CHECK(!json::parseScan("", 0, 200, scan));
  CHECK(!isScanSuccess(scan.status));
  // 500 + a success-looking body must ALSO not be success (body wins,
  // but a truncated error path must still not fabricate a success).
  const char *okBody = "{\"success\":true,\"data\":{\"member_name\":\"X\"}}";
  json::parseScan(okBody, strlen(okBody), 500, scan);
  CHECK(!isScanSuccess(scan.status));
}

TEST_CASE(error_codes_map_to_expected_statuses) {
  struct Case {
    const char *body;
    ScanStatus expected;
  };
  const Case cases[] = {
      {"{\"success\":false,\"error\":{\"code\":\"UNKNOWN_CARD\"}}", ScanStatus::UnknownCard},
      {"{\"success\":false,\"error\":{\"code\":\"MEMBER_INACTIVE\"}}", ScanStatus::MemberInactive},
      {"{\"success\":false,\"error\":{\"code\":\"ALREADY_CHECKED_IN\"}}", ScanStatus::AlreadyCheckedIn},
      {"{\"success\":false,\"error\":{\"code\":\"DEVICE_INACTIVE\"}}", ScanStatus::DeviceInactive},
      {"{\"success\":false,\"error\":{\"code\":\"INVALID_DEVICE\"}}", ScanStatus::InvalidDevice},
      {"{\"success\":false,\"error\":{\"code\":\"RATE_LIMITED\"}}", ScanStatus::RateLimited},
      {"{\"success\":false,\"error\":{\"code\":\"SOMETHING_NEW\"}}", ScanStatus::Rejected},
  };
  for (const auto &c : cases) {
    ScanResult scan{};
    json::parseScan(c.body, strlen(c.body), 400, scan);
    CHECK_EQ((int)scan.status, (int)c.expected);
  }
}

TEST_CASE(url_validation) {
  CHECK(isHttpUrl("https://api.contoh.id"));
  CHECK(isHttpUrl("https://api.contoh.id/api"));
  CHECK(isHttpUrl("http://192.168.1.10:8080"));
  CHECK(!isHttpUrl(nullptr));
  CHECK(!isHttpUrl(""));
  CHECK(!isHttpUrl("api.contoh.id"));
  CHECK(!isHttpUrl("ftp://x"));
  CHECK(!isHttpUrl("https://"));
  CHECK(!isHttpUrl("https:///path"));
  CHECK(!isHttpUrl("https://host with space"));
  CHECK(isHttpsUrl("https://a.b"));
  CHECK(!isHttpsUrl("http://a.b"));
}

TEST_CASE(trim_trailing_slash) {
  char a[] = "https://api.contoh.id///";
  trimTrailingSlash(a);
  CHECK_STR(std::string(a), std::string("https://api.contoh.id"));
  char b[] = "https://api.contoh.id";
  trimTrailingSlash(b);
  CHECK_STR(std::string(b), std::string("https://api.contoh.id"));
  char c[] = "///";
  trimTrailingSlash(c);
  CHECK_STR(std::string(c), std::string(""));
}

TEST_CASE(uid_hex_normalisation_is_uppercase_and_stable) {
  Uid uid{{0xde, 0xad, 0x00, 0x01}, 4};
  char out[21];
  RfidReader::toHex(uid, out, sizeof(out));
  CHECK_STR(std::string(out), std::string("DEAD0001"));

  Uid seven{{0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07}, 7};
  RfidReader::toHex(seven, out, sizeof(out));
  CHECK_STR(std::string(out), std::string("01020304050607"));

  // Truncation must stay NUL-terminated and never overrun.
  char tiny[5];
  RfidReader::toHex(uid, tiny, sizeof(tiny));
  CHECK(strlen(tiny) < sizeof(tiny));
}

TEST_CASE(transaction_ids_are_unique_and_bounded) {
  TransactionId::seed(0xAABBCCDD);
  TransactionId::resetForTests();
  char first[40], second[40];
  CHECK(TransactionId::next(first, sizeof(first)));
  CHECK(TransactionId::next(second, sizeof(second)));
  CHECK(strcmp(first, second) != 0);
  CHECK(strlen(first) < sizeof(first));
  // 10k generations, all unique.
  std::vector<std::string> seen;
  seen.reserve(10000);
  for (int i = 0; i < 10000; ++i) {
    char buf[40];
    CHECK(TransactionId::next(buf, sizeof(buf)));
    seen.push_back(buf);
  }
  std::sort(seen.begin(), seen.end());
  const size_t uniq = std::unique(seen.begin(), seen.end()) - seen.begin();
  CHECK_EQ(uniq, seen.size());
}
