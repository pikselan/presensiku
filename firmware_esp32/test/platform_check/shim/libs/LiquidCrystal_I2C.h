// =====================================================================
//  test/platform_check/shim/libs/LiquidCrystal_I2C.h - signature shim
// =====================================================================
#pragma once

#include "../Arduino.h"

class LiquidCrystal_I2C {
 public:
  LiquidCrystal_I2C(uint8_t lcd_Addr, uint8_t lcd_cols, uint8_t lcd_rows);
  void init();
  void begin(uint8_t cols, uint8_t rows, uint8_t charsize = 0);
  void clear();
  void home();
  void backlight();
  void noBacklight();
  void setCursor(uint8_t col, uint8_t row);
  void print(const char *text);
  void print(const String &text);
  size_t write(uint8_t c);
};
