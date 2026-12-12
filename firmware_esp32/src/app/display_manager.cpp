// =====================================================================
//  display_manager.cpp
// =====================================================================
#include "app/display_manager.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>

#include "config.h"
#include "core/time_util.h"

namespace psk {

namespace {
// These literals must stay ASCII: the HD44780 charset only has the
// first 128 characters reliably available.
constexpr char kArrow[] = "> ";
}  // namespace

bool DisplayManager::begin() {
  if (!display_.begin()) return false;
  display_.invalidate();
  screen_ = Screen::Boot;
  return true;
}

void DisplayManager::setScreen(Screen screen) {
  screen_ = screen;
  dirty_ = true;
}

void DisplayManager::line(uint8_t row, const char *fmt, ...) {
  char buffer[kDisplayWidth + 1];
  va_list args;
  va_start(args, fmt);
  vsnprintf(buffer, sizeof(buffer), fmt, args);
  va_end(args);
  display_.setLine(row, buffer);
}

void DisplayManager::showBoot(const char *stage) {
  setScreen(Screen::Boot);
  line(0, "  PRESENSIKU ESP32  ");
  line(1, "  v%s", FW_VERSION);
  line(2, "  %s", stage ? stage : "Initializing...");
  line(3, "  Please wait...");
}

void DisplayManager::showWifiConnecting(const char *ssid, uint32_t attempt) {
  setScreen(Screen::WifiConnecting);
  line(0, "  MENGHUBUNGKAN     ");
  line(1, "  Wi-Fi...          ");
  line(2, "  SSID: %s", ssid ? ssid : "-");
  line(3, "  Percobaan ke-%u", (unsigned)attempt);
}

void DisplayManager::showConfigAp(const char *apSsid, const char *ip,
                                  const char *apPassword) {
  setScreen(Screen::ConfigAp);
  line(0, "MODE KONFIGURASI    ");
  // The AP itself is WPA2 protected, so the password must be readable by
  // the person physically standing at the device. This is the only
  // secret intentionally rendered on the panel; the device token is
  // never displayed anywhere.
  line(1, "%s", apSsid ? apSsid : "Presensiku-0000");
  line(2, "http://%s", ip ? ip : "192.168.4.1");
  line(3, "Pass: %s", apPassword ? apPassword : "-");
}

void DisplayManager::showStandby(const char *deviceName, const char *timeText,
                                bool serverOnline) {
  setScreen(Screen::Standby);
  line(0, "%s", deviceName && deviceName[0] ? deviceName : "PERANGKAT");
  line(1, serverOnline ? "STATUS: ONLINE      " : "STATUS: OFFLINE     ");
  line(2, "%s", timeText ? timeText : "--:--:--");
  line(3, "Tempelkan kartu RFID");
}

void DisplayManager::showSending(const char *uidHex) {
  setScreen(Screen::Sending);
  line(0, "KARTU TERBACA       ");
  line(1, "UID: %s", uidHex ? uidHex : "-");
  line(2, "Memproses...        ");
  line(3, "Mohon tunggu        ");
}

void DisplayManager::showResult(const ScanResult &result) {
  setScreen(Screen::Result);

  char timeText[16];
  formatClock((uint64_t)(result.serverEpoch > 0 ? result.serverEpoch : 0),
              timeText, sizeof(timeText));

  switch (result.status) {
    case ScanStatus::Success: {
      const char *kind = "ABSENSI";
      if (result.kind == KindCheckIn) kind = "MASUK";
      else if (result.kind == KindCheckOut) kind = "KELUAR";
      line(0, "ABSENSI BERHASIL    ");
      line(1, "%s", result.memberName[0] ? result.memberName : "-");
      line(2, "%s  %s", kind, timeText);
      line(3, "Terima kasih        ");
      break;
    }
    case ScanStatus::UnknownCard:
      line(0, "KARTU TIDAK DIKENAL ");
      line(1, "UID tidak terdaftar ");
      line(2, "Silakan lapor admin ");
      line(3, "%s", timeText);
      break;
    case ScanStatus::MemberInactive:
      line(0, "ANGGOTA TIDAK AKTIF ");
      line(1, "%s", result.memberName[0] ? result.memberName : "-");
      line(2, "Akses ditolak");
      line(3, "%s", timeText);
      break;
    case ScanStatus::AlreadyCheckedIn:
    case ScanStatus::AlreadyCheckedOut:
      line(0, "SUDAH ABSEN         ");
      line(1, "%s", result.memberName[0] ? result.memberName : "-");
      line(2, "%s", result.status == ScanStatus::AlreadyCheckedIn ? "Sudah absen masuk" : "Sudah absen keluar");
      line(3, "%s", timeText);
      break;
    case ScanStatus::Rejected:
      line(0, "ABSENSI DITOLAK     ");
      line(1, "%s", result.memberName[0] ? result.memberName : "-");
      line(2, "%.20s", result.message[0] ? result.message : "Aturan server");
      line(3, "%s", timeText);
      break;
    case ScanStatus::RateLimited:
      line(0, "TERLALU CEPAT       ");
      line(1, "Tunggu sebentar");
      line(2, "Lalu coba lagi      ");
      line(3, "%s", timeText);
      break;
    case ScanStatus::InvalidDevice:
    case ScanStatus::DeviceInactive:
      line(0, "PERANGKAT DITOLAK   ");
      line(1, "Cek Device ID/Token ");
      line(2, "Hubungi admin");
      line(3, "%s", timeText);
      break;
    case ScanStatus::Timeout:
      line(0, "TIDAK ADA JAWABAN   ");
      line(1, "Server tak merespon");
      line(2, "Absensi belum pasti ");
      line(3, "Coba lagi nanti     ");
      break;
    case ScanStatus::Offline:
      line(0, "TIDAK ADA KONEKSI   ");
      line(1, "Absensi tak dicatat");
      line(2, "Server tak tersedia");
      line(3, "Coba lagi nanti     ");
      break;
    case ScanStatus::ServerError:
    case ScanStatus::ProtocolError:
    default:
      line(0, "ABSENSI GAGAL       ");
      line(1, "Kesalahan server    ");
      line(2, "Absensi tak dicatat");
      line(3, "Coba lagi nanti     ");
      break;
  }
}

void DisplayManager::showConnectionTrouble(const char *detail, uint32_t attempt,
                                           uint32_t remainingSec) {
  setScreen(Screen::ConnectionTrouble);
  line(0, "STATUS KONEKSI      ");
  line(1, "%s", detail ? detail : "Terputus");
  line(2, "Mencoba (%u)...", (unsigned)attempt);
  line(3, "Sisa %us ke AP mode", (unsigned)remainingSec);
}

void DisplayManager::showDeviceInvalid(const char *message) {
  setScreen(Screen::DeviceInvalid);
  line(0, "PERANGKAT INVALID");
  line(1, "%.20s", message && message[0] ? message : "Cek Device ID/Token");
  line(2, "Mode konfigurasi    ");
  line(3, "dapat diakses       ");
}

void DisplayManager::showFatalError(const char *title, const char *detail) {
  setScreen(Screen::FatalError);
  line(0, "ERROR SISTEM        ");
  line(1, "%.20s", title ? title : "Unknown");
  line(2, "%.20s", detail ? detail : "");
  line(3, "Restart otomatis... ");
}

void DisplayManager::flush() {
  display_.commit();
  dirty_ = false;
}

}  // namespace psk
