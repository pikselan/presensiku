// =====================================================================
//  buzzer_manager.cpp - central pattern table (tune everything here)
// =====================================================================
#include "app/buzzer_manager.h"

namespace psk {

namespace {

// ---------------------------------------------------------------------
//  PATTERN TABLE  (semua durasi dalam milidetik)
// ---------------------------------------------------------------------
//  BootOk         : dua nada pendek (boot berhasil)
//  ScanDetected   : klik sangat pendek saat kartu terbaca
//  AttendanceOk   : satu bunyi pendek tegas (absensi berhasil)
//  Rejected       : dua bunyi pendek (kartu tidak dikenal / ditolak)
//  ConnectionLost : pola peringatan panjang-pendek-panjang
//  SystemError    : tiga bunyi cepat (kesalahan sistem)
//  ConfigMode     : tiga nada saat masuk mode konfigurasi
//
//  `on = false` segments are silence (gap) with their own duration, so
//  the rhythm is fully explicit and easy to tweak.
// ---------------------------------------------------------------------
using Seg = BuzzerManager::Segment;

constexpr Seg kBootOk[] = {{70, true}, {60, false}, {110, true}};
constexpr Seg kScanDetected[] = {{30, true}};
constexpr Seg kAttendanceOk[] = {{200, true}};
constexpr Seg kRejected[] = {{90, true}, {80, false}, {90, true}};
constexpr Seg kConnectionLost[] = {{350, true}, {120, false}, {120, true},
                                   {120, false}, {350, true}};
constexpr Seg kSystemError[] = {{70, true}, {60, false}, {70, true},
                                {60, false}, {70, true}};
constexpr Seg kConfigMode[] = {{80, true}, {70, false}, {80, true},
                               {70, false}, {180, true}};

template <size_t N>
constexpr uint8_t segCount(const Seg (&)[N]) {
  return static_cast<uint8_t>(N);
}

}  // namespace

BuzzerManager::PatternDef BuzzerManager::lookup(BuzzerPattern id) {
  switch (id) {
    case BuzzerPattern::BootOk:
      return {kBootOk, segCount(kBootOk)};
    case BuzzerPattern::ScanDetected:
      return {kScanDetected, segCount(kScanDetected)};
    case BuzzerPattern::AttendanceOk:
      return {kAttendanceOk, segCount(kAttendanceOk)};
    case BuzzerPattern::Rejected:
      return {kRejected, segCount(kRejected)};
    case BuzzerPattern::ConnectionLost:
      return {kConnectionLost, segCount(kConnectionLost)};
    case BuzzerPattern::SystemError:
      return {kSystemError, segCount(kSystemError)};
    case BuzzerPattern::ConfigMode:
      return {kConfigMode, segCount(kConfigMode)};
    case BuzzerPattern::None:
      break;
  }
  return {nullptr, 0};
}

void BuzzerManager::begin() {
  out_.begin();
  out_.off();
  active_ = false;
  count_ = 0;
  index_ = 0;
  pattern_ = BuzzerPattern::None;
}

void BuzzerManager::play(BuzzerPattern pattern, uint32_t nowMs) {
  const PatternDef def = lookup(pattern);
  if (def.segments == nullptr || def.count == 0) return;

  count_ = def.count > kMaxSegments ? kMaxSegments : def.count;
  for (uint8_t i = 0; i < count_; ++i) segments_[i] = def.segments[i];
  index_ = 0;
  pattern_ = pattern;
  patternStart_ = nowMs;
  active_ = true;
  startSegment(nowMs);
}

void BuzzerManager::stop() {
  out_.off();
  active_ = false;
  count_ = 0;
  index_ = 0;
  pattern_ = BuzzerPattern::None;
}

void BuzzerManager::startSegment(uint32_t nowMs) {
  if (index_ >= count_) {
    stop();
    return;
  }
  segmentStart_ = nowMs;
  if (segments_[index_].on) {
    out_.on();
  } else {
    out_.off();
  }
}

void BuzzerManager::update(uint32_t nowMs) {
  if (!active_) return;

  // Walk cumulative segment boundaries relative to the pattern start so
  // that a single update after an arbitrary millis() jump lands on the
  // correct segment instead of advancing only one step.
  const uint32_t elapsedTotal = (uint32_t)(nowMs - patternStart_);
  uint32_t boundary = 0;
  for (uint8_t i = 0; i < count_; ++i) {
    boundary += segments_[i].durationMs;
    if (elapsedTotal < boundary) {
      if (i != index_) {
        index_ = i;
        startSegment(nowMs - (elapsedTotal - (boundary - segments_[i].durationMs)));
      }
      return;
    }
  }
  // Past the end of the pattern.
  stop();
}

}  // namespace psk
