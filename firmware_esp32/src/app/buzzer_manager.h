// =====================================================================
//  buzzer_manager.h - non-blocking buzzer pattern player
// =====================================================================
//  Patterns are sequences of on/off segments timed with millis().
//  `play()` only schedules; `update()` advances the sequence from the
//  main loop, so a beep never blocks RFID reads or HTTP calls.
//
//  Active vs passive buzzer is handled by the BuzzerOutput
//  implementation (see drivers/buzzer_output_esp32.h); this manager
//  only says "on"/"off", so both buzzer types share the same timing.
//
//  All durations are defined centrally in buzzer_manager.cpp.
// =====================================================================
#pragma once

#include <cstdint>

#include "core/buzzer.h"

namespace psk {

class BuzzerManager {
 public:
  explicit BuzzerManager(BuzzerOutput &out) : out_(out) {}

  void begin();
  void play(BuzzerPattern pattern, uint32_t nowMs);
  void stop();

  // Call every loop iteration. Cheap when idle.
  void update(uint32_t nowMs);

  bool busy() const { return active_ && index_ < count_; }
  BuzzerPattern current() const { return pattern_; }

  // Maximum number of on/off segments in one pattern.
  static constexpr uint8_t kMaxSegments = 6;

  // One step of a pattern. `on` true = buzzer sounds for `durationMs`.
  struct Segment {
    uint16_t durationMs;
    bool on;
  };

  struct PatternDef {
    const Segment *segments;
    uint8_t count;
  };

 private:
  static PatternDef lookup(BuzzerPattern id);
  void startSegment(uint32_t nowMs);

  BuzzerOutput &out_;
  BuzzerPattern pattern_ = BuzzerPattern::None;
  Segment segments_[kMaxSegments];
  uint8_t count_ = 0;
  uint8_t index_ = 0;
  uint32_t patternStart_ = 0;
  uint32_t segmentStart_ = 0;
  bool active_ = false;
};

}  // namespace psk
