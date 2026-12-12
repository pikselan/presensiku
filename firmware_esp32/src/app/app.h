// =====================================================================
//  app.h - top-level state machine (platform independent)
// =====================================================================
//  States (per spec):
//    BOOT, INIT_HARDWARE, CHECK_CONFIG, AP_MODE, WIFI_CONNECTING,
//    SERVER_CHECK, STANDBY, RFID_READING, ATTENDANCE_REQUEST,
//    ATTENDANCE_RESULT, RECONNECT, ERROR
//
//  Every hardware dependency is injected through an interface, so the
//  full workflow runs in host tests with simulated Wi-Fi, server, LCD,
//  buzzer and RFID reader. The ESP32 build wires the same App to real
//  drivers (see src/main.cpp).
//
//  Invariants enforced here:
//   1. Attendance requests start only while the server is proven
//      online (Netcheck gate) - no offline attendance, ever.
//   2. Nothing is persisted for later delivery; no queue exists.
//   3. All waiting is expressed with millis() comparisons.
// =====================================================================
#pragma once

#include <cstdint>

#include "app/attendance_manager.h"
#include "app/buzzer_manager.h"
#include "app/display_manager.h"
#include "app/led_manager.h"
#include "app/network_supervisor.h"
#include "core/api_client.h"
#include "core/platform_services.h"
#include "core/rfid.h"
#include "core/settings.h"
#include "core/wifi.h"

namespace psk {

// Provisioning portal abstraction (ESP32: WebServer + DNSServer).
class ProvisioningServer {
 public:
  virtual ~ProvisioningServer() = default;

  // Starts the captive HTTP server on the AP. Password may be nullptr.
  virtual bool begin(const char *apSsid, const char *apPassword) = 0;
  virtual void end() = 0;
  virtual bool active() const = 0;

  // Serves pending HTTP requests. Cheap when idle.
  virtual void handle() = 0;

  // If the user submitted a new configuration, copies it into `out`
  // and returns true exactly once.
  virtual bool takePendingSubmission(Settings &out) = 0;

  // Publishes the verification outcome for the browser to poll.
  virtual void setVerificationResult(bool ok, const char *message) = 0;

  // Brute-force protection diagnostic.
  virtual bool lockedOut() const = 0;

  // IP address of the AP (e.g. "192.168.4.1") for the LCD.
  virtual const char *apIp() const = 0;
};

enum class AppState : uint8_t {
  BOOT = 0,
  INIT_HARDWARE,
  CHECK_CONFIG,
  AP_MODE,
  WIFI_CONNECTING,
  SERVER_CHECK,
  STANDBY,
  RFID_READING,
  ATTENDANCE_REQUEST,
  ATTENDANCE_RESULT,
  RECONNECT,
  ERROR,
};

const char *appStateName(AppState s);

struct AppDeps {
  Wifi &wifi;
  SettingsStore &store;
  Settings &settings;             // live configuration (shared with ApiClient)
  RfidReader &rfid;
  DisplayManager &display;
  LedManager &led;
  BuzzerManager &buzzer;
  ApiClient &api;
  AttendanceManager &attendance;
  ProvisioningServer &provisioning;
  PlatformServices &platform;
};

class App {
 public:
  explicit App(const AppDeps &deps);

  void begin(uint32_t nowMs);
  void tick(uint32_t nowMs);

  AppState state() const { return state_; }
  const Settings &settings() const { return settings_; }
  bool deviceVerified() const { return deviceVerified_; }
  bool serverOnline(uint32_t nowMs) const { return net_.online(nowMs); }
  const NetworkSupervisor &network() const { return net_; }

  struct Diag {
    AppState state;
    bool wifiConnected;
    bool serverOk;
    bool deviceValid;
    uint32_t scans;
    uint32_t successes;
    uint32_t failures;
    int32_t rssi;
    uint32_t reconnectRemainingSec;
  };
  Diag diag(uint32_t nowMs) const;

 private:
  void enter(AppState next, uint32_t nowMs);

  // state handlers
  void onBoot(uint32_t nowMs);
  void onInitHardware(uint32_t nowMs);
  void onCheckConfig(uint32_t nowMs);
  void onApMode(uint32_t nowMs);
  void onWifiConnecting(uint32_t nowMs);
  void onServerCheck(uint32_t nowMs);
  void onStandby(uint32_t nowMs);
  void onRfidReading(uint32_t nowMs);
  void onAttendanceRequest(uint32_t nowMs);
  void onAttendanceResult(uint32_t nowMs);
  void onReconnect(uint32_t nowMs);
  void onError(uint32_t nowMs);

  // helpers
  void ensureApPassword();
  void beginWifiAttempt(uint32_t nowMs, bool redraw = true);
  void goOnline(uint32_t nowMs, const char *deviceName);
  void goOffline(uint32_t nowMs, const char *detail, bool beep);
  void serviceRoutineCalls(uint32_t nowMs);
  void startProvisioning(uint32_t nowMs);
  void stopProvisioning();
  void serviceProvisioning(uint32_t nowMs);
  void beginVerification(const Settings &candidate, uint32_t nowMs);
  void advanceVerification(uint32_t nowMs);
  void finishVerification(bool ok, uint32_t nowMs);
  void retryStoredConfig(uint32_t nowMs);
  void refreshStandby(uint32_t nowMs);
  void redrawTrouble(uint32_t nowMs);
  void pollRfid(uint32_t nowMs);

  AppDeps deps_;
  Settings &settings_;

  AppState state_ = AppState::BOOT;
  uint32_t stateSince_ = 0;
  uint32_t bootAt_ = 0;

  NetworkSupervisor net_{};

  bool hardwareReady_ = false;
  bool deviceVerified_ = false;
  uint8_t rfidInitAttempts_ = 0;

  // routine API cadence
  uint32_t nextHealthAt_ = 0;
  uint32_t nextHeartbeatAt_ = 0;

  // wifi/reconnect bookkeeping
  uint8_t connectAttempts_ = 0;
  uint32_t attemptStartedAt_ = 0;
  uint32_t lastReconnectAttemptAt_ = 0;
  uint32_t lastProbeAt_ = 0;
  uint32_t lastConnectingRedrawAt_ = 0;
  char troubleDetail_[24]{};

  // provisioning
  bool provisioningActive_ = false;
  uint32_t portalGraceUntil_ = 0;
  char apSsid_[40]{};

  // non-blocking verification of a submitted configuration
  enum class VerifyPhase : uint8_t { Idle, Connecting, Health };
  VerifyPhase verifyPhase_ = VerifyPhase::Idle;
  Settings verifyCandidate_{};
  Settings verifyBackup_{};
  uint32_t verifyStartedAt_ = 0;
  uint32_t verifyHealthAt_ = 0;
  bool verifyHealthTried_ = false;

  // attendance
  Uid pendingUid_{};
  bool hasPendingUid_ = false;
  ScanResult result_{};
  uint8_t retries_ = 0;
  uint32_t resultShownAt_ = 0;
  bool dropLinkAfterResult_ = false;

  // display cadence
  uint32_t nextStandbyRedrawAt_ = 0;
  uint32_t nextTroubleRedrawAt_ = 0;
  uint32_t nextRfidPollAt_ = 0;
  uint32_t identityRetryAt_ = 0;

  // last device name announced by the server
  char deviceName_[24]{};
  char provisionedName_[24]{};

  // counters
  uint32_t scanCount_ = 0;
  uint32_t scanSuccess_ = 0;
  uint32_t scanFailure_ = 0;
};

}  // namespace psk
