#!/usr/bin/env bash
# =====================================================================
#  run_host_tests.sh - compile & run the firmware logic on the host
# =====================================================================
#  This is NOT a replacement for building the ESP32 target; it exercises
#  the platform-independent state machine, API parsing, LED/buzzer
#  patterns and provisioning flow against a simulated server.
#
#  Requirements: g++ (C++17), bash, repo checkout at firmware_esp32/.
#  ArduinoJson headers are fetched on demand by tools/fetch_test_deps.sh
#  (they are third-party code and are deliberately not committed).
#
#  Usage:
#    ./test/host/run_host_tests.sh            # build + run all tests
#    ./test/host/run_host_tests.sh --verbose  # show passing checks
#    SANITIZE=1 ./test/host/run_host_tests.sh # ASan + UBSan + LeakSanitizer
#    CXX=clang++ ./test/host/run_host_tests.sh
# =====================================================================
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "${HERE}/../.." && pwd)"
BUILD="${ROOT}/.host_build"
BIN="${BUILD}/host_tests"

CXX="${CXX:-g++}"
CXXFLAGS=(
  -std=c++17 -O1 -g
  -Wall -Wextra -Wno-unused-parameter
  -I"${ROOT}/include"
  -I"${ROOT}/src"
  -I"${HERE}/shim"
  -I"${HERE}/sim"
  -I"${HERE}/vendor/ArduinoJson/src"
  -I"${HERE}/tests"
)

# Optional memory/UB checking. Slower (~30 s) but catches buffer overruns
# and leaks that a plain build hides.
if [ "${SANITIZE:-0}" = "1" ]; then
  CXXFLAGS+=(-fsanitize=address,undefined -fno-omit-frame-pointer)
fi

mkdir -p "${BUILD}"

# Third-party headers used by the tests are not vendored in git; fetch
# them once per clone.
AJ="${HERE}/vendor/ArduinoJson/src/ArduinoJson.h"
if [ ! -f "${AJ}" ]; then
  echo "== ArduinoJson headers missing, fetching"
  "${ROOT}/tools/fetch_test_deps.sh"
fi

SOURCES=(
  "${ROOT}/src/core/api.cpp"
  "${ROOT}/src/core/api_client.cpp"
  "${ROOT}/src/core/log.cpp"
  "${ROOT}/src/core/rfid.cpp"
  "${ROOT}/src/core/settings.cpp"
  "${ROOT}/src/core/time_util.cpp"
  "${ROOT}/src/core/url.cpp"
  "${ROOT}/src/app/app.cpp"
  "${ROOT}/src/app/attendance_manager.cpp"
  "${ROOT}/src/app/buzzer_manager.cpp"
  "${ROOT}/src/app/display_manager.cpp"
  "${ROOT}/src/app/led_manager.cpp"
  "${ROOT}/src/app/network_supervisor.cpp"
  "${HERE}/tests/main.cpp"
)

# Every test_*.cpp in tests/ is compiled automatically.
for f in "${HERE}"/tests/test_*.cpp; do
  [ -e "$f" ] || continue
  SOURCES+=("$f")
done

echo "== Compiling host tests ($(${CXX} --version | head -1))"
"${CXX}" "${CXXFLAGS[@]}" "${SOURCES[@]}" -o "${BIN}"

echo "== Running"
"${BIN}" "$@"
