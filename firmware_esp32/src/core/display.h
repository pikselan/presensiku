// =====================================================================
//  display.h - abstract 20x4 character display
// =====================================================================
//  The core only speaks to this interface. The ESP32 implementation
//  drives a LiquidCrystal_I2C (PCF8574 backpack); host tests use a
//  simulated framebuffer. All methods are cheap (no blocking delays).
// =====================================================================
#pragma once

#include <cstddef>
#include <cstdint>

namespace psk {

class Display {
 public:
  virtual ~Display() = default;

  // Power-up / configure the panel. Returns false when hardware is absent.
  virtual bool begin() = 0;

  // Write one line (0..3), padded/truncated to the panel width.
  // Only changed lines are actually written on the real panel, so
  // calling this every tick is safe and avoids clear()+flicker.
  virtual void setLine(uint8_t row, const char *text) = 0;

  // Force all four lines to be rewritten on the next update.
  virtual void invalidate() = 0;

  // Apply pending line changes to the panel.
  virtual void commit() = 0;
};

// Maximum width any display/layout code may rely on.
constexpr size_t kDisplayWidth = 20;

}  // namespace psk
