# Platform layer type check

`run_platform_check.sh` compiles `src/platform/esp32/*` and `src/drivers/*`
with `-fsyntax-only` against a **signature-only shim** of the Arduino-ESP32
API (`shim/`). It catches API drift and typos without downloading the
200 MB Xtensa toolchain.

It does **not** replace a real `pio run`: it cannot catch linker
problems, ESP32-specific warnings, or memory usage. Always run
`pio run` on a machine with network access before flashing.
