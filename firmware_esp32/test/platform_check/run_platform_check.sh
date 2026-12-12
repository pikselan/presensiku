#!/usr/bin/env bash
# =====================================================================
#  run_platform_check.sh - syntax/type check of the ESP32 platform layer
# =====================================================================
#  Compiles src/platform/esp32/*, src/drivers/* and src/main.cpp with
#  -fsyntax-only against a signature-only Arduino-ESP32 shim. Useful in
#  CI and in sandboxes without access to the PlatformIO package registry.
#
#  This is a TYPE CHECK, not a build: it cannot detect link errors or
#  Xtensa codegen issues. Run `pio run` before flashing.
# =====================================================================
set -uo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "${HERE}/../.." && pwd)"
CXX="${CXX:-g++}"

FLAGS=(
  -std=gnu++17 -fsyntax-only
  -Wall -Wextra -Wno-unused-parameter
  -I"${HERE}/shim"
  -I"${HERE}/shim/libs"
  -I"${ROOT}/include"
  -I"${ROOT}/src"
  -I"${ROOT}/test/host/vendor/ArduinoJson/src"
)

FILES=(
  "${ROOT}/src/main.cpp"
  "${ROOT}/src/certs/root_ca.cpp"
  "${ROOT}/src/drivers/lcd_i2c_display.cpp"
  "${ROOT}/src/drivers/status_led_esp32.cpp"
  "${ROOT}/src/drivers/buzzer_output_esp32.cpp"
  "${ROOT}/src/drivers/rfid_mfrc522.cpp"
  "${ROOT}/src/platform/esp32/wifi_esp32.cpp"
  "${ROOT}/src/platform/esp32/settings_store_nvs.cpp"
  "${ROOT}/src/platform/esp32/http_client_esp32.cpp"
  "${ROOT}/src/platform/esp32/platform_esp32.cpp"
  "${ROOT}/src/platform/esp32/provisioning_server_esp32.cpp"
)

fail=0
for f in "${FILES[@]}"; do
  printf '  checking %s\n' "${f#${ROOT}/}"
  if ! "${CXX}" "${FLAGS[@]}" "$f"; then
    fail=1
  fi
done

# Also check the ESP-IDF 2.x compatibility branches (no ESP_ARDUINO_VERSION_MAJOR).
printf '  checking 2.x compatibility branches\n'
for f in "${ROOT}/src/drivers/status_led_esp32.cpp" \
         "${ROOT}/src/drivers/buzzer_output_esp32.cpp" \
         "${ROOT}/src/main.cpp"; do
  if ! "${CXX}" "${FLAGS[@]}" -DESP_ARDUINO_VERSION_MAJOR=2 "$f"; then
    fail=1
  fi
done

if [ "$fail" -ne 0 ]; then
  echo "PLATFORM CHECK FAILED"
  exit 1
fi
echo "Platform layer type check: OK"
