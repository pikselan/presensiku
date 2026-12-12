// =====================================================================
//  lcd_i2c_display.h - 20x4 HD44780 via PCF8574 I2C backpack
// =====================================================================
//  Library: marcoschwartz/LiquidCrystal_I2C (or the compatible
//  johnrickman fork). Both expose the same API used here.
//
//  Only changed lines are written, so the main loop can call setLine()
//  every tick without flooding the 100 kHz I2C bus.
// =====================================================================
#pragma once

#include <LiquidCrystal_I2C.h>

#include "config.h"
#include "core/display.h"

namespace psk {

class LcdI2cDisplay : public Display {
 public:
  LcdI2cDisplay()
      : lcd_(LCD_I2C_ADDRESS, LCD_COLS, LCD_ROWS) {}

  bool begin() override;
  void setLine(uint8_t row, const char *text) override;
  void invalidate() override;
  void commit() override;

 private:
  LiquidCrystal_I2C lcd_;
  char cache_[LCD_ROWS][LCD_COLS + 1];
  char pending_[LCD_ROWS][LCD_COLS + 1];
  bool valid_[LCD_ROWS];
  bool dirty_[LCD_ROWS];
};

}  // namespace psk
