// =====================================================================
//  lcd_i2c_display.cpp
// =====================================================================
#include "drivers/lcd_i2c_display.h"

#include <Wire.h>

#include <cstring>

#include "config.h"

namespace psk {

namespace {
void padCopy(char *dst, const char *src, size_t width) {
  size_t i = 0;
  if (src != nullptr) {
    for (; i < width && src[i] != '\0'; ++i) dst[i] = src[i];
  }
  for (; i < width; ++i) dst[i] = ' ';
  dst[width] = '\0';
}
}  // namespace

bool LcdI2cDisplay::begin() {
  Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);
  lcd_.init();
  lcd_.backlight();
  lcd_.clear();
  for (uint8_t r = 0; r < LCD_ROWS; ++r) {
    cache_[r][0] = '\0';
    pending_[r][0] = '\0';
    valid_[r] = false;
    dirty_[r] = false;
  }
  return true;
}

void LcdI2cDisplay::setLine(uint8_t row, const char *text) {
  if (row >= LCD_ROWS) return;
  padCopy(pending_[row], text, LCD_COLS);
  dirty_[row] = true;
}

void LcdI2cDisplay::invalidate() {
  for (uint8_t r = 0; r < LCD_ROWS; ++r) valid_[r] = false;
}

void LcdI2cDisplay::commit() {
  for (uint8_t r = 0; r < LCD_ROWS; ++r) {
    if (!dirty_[r]) continue;
    dirty_[r] = false;
    if (valid_[r] && strcmp(cache_[r], pending_[r]) == 0) continue;
    memcpy(cache_[r], pending_[r], LCD_COLS + 1);
    valid_[r] = true;
    // No clear(): just position the cursor and overwrite 20 chars.
    lcd_.setCursor(0, r);
    lcd_.print(pending_[r]);
  }
}

}  // namespace psk
