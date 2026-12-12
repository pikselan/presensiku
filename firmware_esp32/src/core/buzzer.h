// =====================================================================
//  buzzer.h - non-blocking buzzer pattern player
// =====================================================================
//  The core requests named patterns; BuzzerManager (in app/) expands
//  them into on/off segments of milliseconds and calls {isOn} through
//  the {@link BuzzerOutput} hardware abstraction. Nothing here blocks
//  or uses delay().
// =====================================================================
#pragma once

#include <cstddef>
#include <cstdint>

namespace psk {

// Low level: drive the transistor/pin. Implementations must be cheap.
class BuzzerOutput {
 public:
  virtual ~BuzzerOutput() = default;
  virtual void begin() = 0;
  virtual void on() = 0;
  virtual void off() = 0;
};

// Named patterns used by the state machine.
enum class BuzzerPattern : uint8_t {
  None = 0,
  BootOk,          // boot berhasil: satu bunyi pendek (naik)
  ScanDetected,    // kartu terdeteksi, permintaan dikirim
  AttendanceOk,    // absensi berhasil: satu bunyi pendek
  Rejected,        // kartu tidak dikenal/absensi ditolak: dua bunyi
  ConnectionLost,  // koneksi terputus: pola peringatan singkat
  SystemError,     // kesalahan sistem: pola khusus
  ConfigMode,      // masuk mode konfigurasi: tiga nada
};

}  // namespace psk
