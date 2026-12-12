// =====================================================================
//  app.cpp - the attendance state machine
// =====================================================================
//  Golden rule: only the server records attendance. When the link or
//  the VPS is down the device refuses cards and stores nothing.
// =====================================================================
#include "app/app.h"

#include <cstdio>
#include <cstring>

#include "config.h"
#include "core/log.h"
#include "core/time_util.h"
#include "core/url.h"

namespace psk {

namespace {

const char *const kStateNames[] = {
    "BOOT",         "INIT_HARDWARE",     "CHECK_CONFIG",  "AP_MODE",
    "WIFI_CONNECTING", "SERVER_CHECK",   "STANDBY",       "RFID_READING",
    "ATTENDANCE_REQUEST", "ATTENDANCE_RESULT", "RECONNECT", "ERROR"};

constexpr uint32_t kInvalidIdentityHoldMs = 15000;  // before offering AP mode
constexpr uint32_t kReconnectProbeMs = 15000;       // health probe while down
constexpr uint32_t kReconnectRetryMs = 8000;        // STA retry spacing
constexpr uint32_t kBootSplashMs = 400;
// Time the config portal stays up after a successful verification so the
// browser can read the final /status answer before the AP disappears.
constexpr uint32_t kPortalGraceMs = 8000;

void copyStr(char *dst, size_t dstLen, const char *src) {
  if (dstLen == 0) return;
  if (src == nullptr) {
    dst[0] = '\0';
    return;
  }
  size_t i = 0;
  for (; i + 1 < dstLen && src[i] != '\0'; ++i) dst[i] = src[i];
  dst[i] = '\0';
}

}  // namespace

const char *appStateName(AppState s) {
  const size_t idx = static_cast<size_t>(s);
  if (idx < sizeof(kStateNames) / sizeof(kStateNames[0])) return kStateNames[idx];
  return "UNKNOWN";
}

App::App(const AppDeps &deps) : deps_(deps), settings_(deps.settings) {}

void App::begin(uint32_t nowMs) {
  bootAt_ = nowMs;
  stateSince_ = nowMs;
  state_ = AppState::BOOT;
  net_.begin(nowMs);
  deps_.led.begin(nowMs);
  deps_.led.setMode(LedMode::Boot, nowMs);
  deps_.buzzer.begin();
  deps_.display.begin();
}

App::Diag App::diag(uint32_t nowMs) const {
  Diag d{};
  d.state = state_;
  NetworkInfo info = deps_.wifi.info();
  d.wifiConnected = info.connected;
  d.rssi = info.rssi;
  d.serverOk = net_.online(nowMs);
  d.deviceValid = deviceVerified_;
  d.scans = scanCount_;
  d.successes = scanSuccess_;
  d.failures = scanFailure_;
  d.reconnectRemainingSec = net_.reconnectRemainingSec(nowMs);
  return d;
}

void App::tick(uint32_t nowMs) {
  deps_.led.update(nowMs);
  deps_.buzzer.update(nowMs);

  // The portal must stay responsive in AP_MODE and RECONNECT (AP+STA).
  if (provisioningActive_) {
    if (portalGraceUntil_ != 0 && (int32_t)(nowMs - portalGraceUntil_) >= 0) {
      portalGraceUntil_ = 0;
      if (state_ != AppState::AP_MODE && state_ != AppState::RECONNECT) {
        stopProvisioning();
      }
    } else {
      serviceProvisioning(nowMs);
    }
  }

  switch (state_) {
    case AppState::BOOT: onBoot(nowMs); break;
    case AppState::INIT_HARDWARE: onInitHardware(nowMs); break;
    case AppState::CHECK_CONFIG: onCheckConfig(nowMs); break;
    case AppState::AP_MODE: onApMode(nowMs); break;
    case AppState::WIFI_CONNECTING: onWifiConnecting(nowMs); break;
    case AppState::SERVER_CHECK: onServerCheck(nowMs); break;
    case AppState::STANDBY: onStandby(nowMs); break;
    case AppState::RFID_READING: onRfidReading(nowMs); break;
    case AppState::ATTENDANCE_REQUEST: onAttendanceRequest(nowMs); break;
    case AppState::ATTENDANCE_RESULT: onAttendanceResult(nowMs); break;
    case AppState::RECONNECT: onReconnect(nowMs); break;
    case AppState::ERROR: onError(nowMs); break;
  }

  deps_.display.flush();
}

void App::enter(AppState next, uint32_t nowMs) {
  state_ = next;
  stateSince_ = nowMs;
}

// ---------------------------------------------------------------------
//  BOOT
// ---------------------------------------------------------------------
void App::onBoot(uint32_t nowMs) {
  deps_.led.setMode(LedMode::Boot, nowMs);
  deps_.display.showBoot("Booting...");
  if ((uint32_t)(nowMs - bootAt_) < kBootSplashMs) return;
  enter(AppState::INIT_HARDWARE, nowMs);
}

// ---------------------------------------------------------------------
//  INIT_HARDWARE
// ---------------------------------------------------------------------
void App::onInitHardware(uint32_t nowMs) {
  deps_.display.showBoot("Init hardware...");

  hardwareReady_ = deps_.rfid.begin();
  if (!hardwareReady_) {
    if (++rfidInitAttempts_ < 3) return;  // retry on the next ticks
    PSK_LOG_ERROR("RFID init gagal setelah 3 percobaan");
    deps_.display.showFatalError("RFID RC522", "Tidak terdeteksi");
    deps_.led.setMode(LedMode::ErrorFlash, nowMs);
    deps_.buzzer.play(BuzzerPattern::SystemError, nowMs);
    enter(AppState::ERROR, nowMs);
    return;
  }

  deps_.store.load(settings_);
  enter(AppState::CHECK_CONFIG, nowMs);
}

// ---------------------------------------------------------------------
//  CHECK_CONFIG
// ---------------------------------------------------------------------
void App::onCheckConfig(uint32_t nowMs) {
  deps_.display.showBoot("Cek konfigurasi");
  ensureApPassword();

  if (!settings_.hasWifiAndServer() || !isHttpUrl(settings_.serverUrl)) {
    PSK_LOG_WARN("Konfigurasi belum lengkap, masuk mode AP");
    startProvisioning(nowMs);
    enter(AppState::AP_MODE, nowMs);
    return;
  }

  connectAttempts_ = 0;
  beginWifiAttempt(nowMs);
  enter(AppState::WIFI_CONNECTING, nowMs);
}

void App::ensureApPassword() {
  if (settings_.apPassword[0] != '\0') return;

  // 10 chars from ~49-bit alphabet using the hardware RNG, then persist
  // so the password printed on screen stays valid across reboots.
  static const char kAlphabet[] = "abcdefghjkmnpqrstuvwxyz23456789";
  char generated[11];
  for (size_t i = 0; i < 10; ++i) {
    generated[i] = kAlphabet[deps_.platform.random32() % (sizeof(kAlphabet) - 1)];
  }
  generated[10] = '\0';
  copyStr(settings_.apPassword, sizeof(settings_.apPassword), generated);
  deps_.store.save(settings_);
  PSK_LOG_INFO("Password AP dibuat dan disimpan di NVS");
}

// ---------------------------------------------------------------------
//  WIFI_CONNECTING
// ---------------------------------------------------------------------
void App::beginWifiAttempt(uint32_t nowMs, bool redraw) {
  connectAttempts_++;
  attemptStartedAt_ = nowMs;
  lastConnectingRedrawAt_ = nowMs;
  deps_.wifi.connectSta(settings_.ssid, settings_.password);
  deps_.led.setMode(LedMode::Connecting, nowMs);
  if (redraw) {
    // During RECONNECT the troubleshooting screen owns the LCD, so a
    // background STA retry must not overwrite it.
    deps_.display.showWifiConnecting(settings_.ssid, connectAttempts_);
  }
}

void App::onWifiConnecting(uint32_t nowMs) {
  const WifiState st = deps_.wifi.staState();
  if (st == WifiState::Connected) {
    net_.noteWifi(nowMs, true);
    enter(AppState::SERVER_CHECK, nowMs);
    return;
  }
  if (st == WifiState::Failed ||
      (uint32_t)(nowMs - attemptStartedAt_) >= WIFI_CONNECT_TIMEOUT_MS) {
    if (connectAttempts_ < 2) {
      beginWifiAttempt(nowMs);
      return;
    }
    goOffline(nowMs, "Wi-Fi gagal", true);
    return;
  }
  if ((uint32_t)(nowMs - lastConnectingRedrawAt_) >= 1000U) {
    lastConnectingRedrawAt_ = nowMs;
    deps_.display.showWifiConnecting(settings_.ssid, connectAttempts_);
  }
}

// ---------------------------------------------------------------------
//  SERVER_CHECK - the gate between "Wi-Fi link" and "really online"
// ---------------------------------------------------------------------
void App::onServerCheck(uint32_t nowMs) {
  deps_.display.showBoot("Verifikasi server");

  if (isHttpsUrl(settings_.serverUrl) && !deps_.platform.clockReady()) {
    deps_.platform.ensureClockSynced();
  }

  const HealthInfo info = deps_.api.checkHealth(nowMs, true);
  if (info.status == HealthStatus::Ok) {
    goOnline(nowMs, info.deviceName);
    return;
  }
  if (info.status == HealthStatus::Invalid ||
      info.status == HealthStatus::Inactive) {
    deviceVerified_ = false;
    deps_.display.showDeviceInvalid(info.message);
    deps_.led.setMode(LedMode::ConfigAp, nowMs);
    // One deadline, not a per-tick restart, otherwise the countdown never
    // elapses and the provisioning portal never opens.
    if (identityRetryAt_ == 0) {
      identityRetryAt_ = nowMs + kInvalidIdentityHoldMs;
      deps_.buzzer.play(BuzzerPattern::Rejected, nowMs);
    }
    if ((int32_t)(nowMs - identityRetryAt_) >= 0) {
      identityRetryAt_ = 0;
      startProvisioning(nowMs);
      enter(AppState::AP_MODE, nowMs);
    }
    return;
  }
  identityRetryAt_ = 0;

  // Network / server / protocol failure: never assume online.
  goOffline(nowMs, "Server tak terjangkau", true);
}

void App::goOnline(uint32_t nowMs, const char *deviceName) {
  deviceVerified_ = true;
  identityRetryAt_ = 0;
  if (deviceName && deviceName[0]) {
    copyStr(deviceName_, sizeof(deviceName_), deviceName);
  }
  net_.leaveReconnect(nowMs);
  net_.noteServerContact(nowMs);
  net_.leaveApFallback();

  nextHealthAt_ = nowMs + HEALTH_INTERVAL_MS;
  nextHeartbeatAt_ = nowMs + HEARTBEAT_INTERVAL_MS;
  nextStandbyRedrawAt_ = nowMs;

  deps_.led.setMode(LedMode::Online, nowMs);
  deps_.buzzer.play(BuzzerPattern::BootOk, nowMs);
  refreshStandby(nowMs);
  PSK_LOG_INFO("Server memverifikasi perangkat, standby");
  enter(AppState::STANDBY, nowMs);
}

void App::goOffline(uint32_t nowMs, const char *detail, bool beep) {
  deviceVerified_ = false;
  copyStr(troubleDetail_, sizeof(troubleDetail_), detail ? detail : "Terputus");

  const bool firstEntry = state_ != AppState::RECONNECT;
  if (firstEntry) {
    net_.enterReconnect(nowMs);
    connectAttempts_ = 0;
    lastReconnectAttemptAt_ = 0;
    lastProbeAt_ = 0;
    // One short warning beep only, never repeated during reconnect.
    if (beep) deps_.buzzer.play(BuzzerPattern::ConnectionLost, nowMs);
    // AP+STA: the setup page stays reachable while we reconnect.
    startProvisioning(nowMs);
    PSK_LOG_WARN("Koneksi terputus: %s", troubleDetail_);
  }
  deps_.led.setMode(LedMode::Offline, nowMs);
  nextTroubleRedrawAt_ = nowMs;
  enter(AppState::RECONNECT, nowMs);
}

// ---------------------------------------------------------------------
//  STANDBY
// ---------------------------------------------------------------------
void App::onStandby(uint32_t nowMs) {
  deps_.led.setMode(LedMode::Online, nowMs);

  if ((int32_t)(nowMs - nextStandbyRedrawAt_) >= 0) {
    nextStandbyRedrawAt_ = nowMs + 1000;
    refreshStandby(nowMs);
  }

  // Wi-Fi association loss is detected immediately: there is no point
  // waiting for the 180 s server timeout when the link is already gone.
  if (deps_.wifi.staState() != WifiState::Connected) {
    net_.noteWifi(nowMs, false);
    goOffline(nowMs, "Wi-Fi terputus", true);
    return;
  }

  serviceRoutineCalls(nowMs);
  if (state_ != AppState::STANDBY) return;  // a failed call demoted us
  if (!net_.online(nowMs)) {
    goOffline(nowMs, "Server timeout", true);
    return;
  }

  pollRfid(nowMs);
}

void App::refreshStandby(uint32_t nowMs) {
  char clock[24];
  formatDateTime(deps_.api.estimatedServerEpoch(nowMs), clock, sizeof(clock));
  const char *name = deviceName_[0] ? deviceName_ : settings_.deviceId;
  deps_.display.showStandby(name, clock, net_.online(nowMs));
}

void App::serviceRoutineCalls(uint32_t nowMs) {
  if ((int32_t)(nowMs - nextHealthAt_) >= 0) {
    nextHealthAt_ = nowMs + HEALTH_INTERVAL_MS;
    const HealthInfo info = deps_.api.checkHealth(nowMs, false);
    switch (info.status) {
      case HealthStatus::Ok:
        net_.noteServerContact(nowMs);
        deviceVerified_ = true;
        if (info.deviceName[0]) {
          copyStr(deviceName_, sizeof(deviceName_), info.deviceName);
        }
        break;
      case HealthStatus::Invalid:
      case HealthStatus::Inactive:
        deviceVerified_ = false;
        goOffline(nowMs, "Perangkat ditolak", false);
        return;
      case HealthStatus::Network:
      case HealthStatus::Server:
      case HealthStatus::Protocol:
        net_.noteTransportFailure(nowMs);
        break;
    }
  }

  if ((int32_t)(nowMs - nextHeartbeatAt_) >= 0) {
    nextHeartbeatAt_ = nowMs + HEARTBEAT_INTERVAL_MS;
    int32_t epoch = 0;
    if (deps_.api.sendHeartbeat(nowMs, epoch)) {
      net_.noteServerContact(nowMs);
    } else {
      net_.noteTransportFailure(nowMs);
    }
  }
}

void App::pollRfid(uint32_t nowMs) {
  if ((int32_t)(nowMs - nextRfidPollAt_) < 0) return;
  nextRfidPollAt_ = nowMs + RFID_READ_INTERVAL_MS;

  Uid uid{};
  if (!deps_.rfid.pollUid(nowMs, uid)) return;
  if (deps_.attendance.isDuplicate(uid, nowMs)) return;
  pendingUid_ = uid;
  hasPendingUid_ = true;
  enter(AppState::RFID_READING, nowMs);
}

// ---------------------------------------------------------------------
//  RFID_READING
// ---------------------------------------------------------------------
void App::onRfidReading(uint32_t nowMs) {
  if (!hasPendingUid_) {
    enter(AppState::STANDBY, nowMs);
    return;
  }

  // Final gate: refuse the scan unless the server path is proven RIGHT
  // NOW and the device identity is verified. This is the guarantee that
  // no attendance is ever attempted while the server is unavailable.
  if (!net_.online(nowMs) || !deviceVerified_) {
    hasPendingUid_ = false;
    deps_.rfid.releaseCard();
    goOffline(nowMs, "Server tidak siap", false);
    return;
  }

  if (!deps_.attendance.begin(pendingUid_, nowMs)) {
    hasPendingUid_ = false;
    deps_.rfid.releaseCard();
    enter(AppState::STANDBY, nowMs);
    return;
  }

  scanCount_++;
  hasPendingUid_ = false;
  deps_.buzzer.play(BuzzerPattern::ScanDetected, nowMs);
  deps_.display.showSending(deps_.attendance.uidHex());
  deps_.led.setMode(LedMode::Busy, nowMs);
  retries_ = 0;
  PSK_LOG_INFO("Scan UID %s tx %s", deps_.attendance.uidHex(),
               deps_.attendance.transactionId());
  enter(AppState::ATTENDANCE_REQUEST, nowMs);
}

// ---------------------------------------------------------------------
//  ATTENDANCE_REQUEST - one HTTP round trip per tick
// ---------------------------------------------------------------------
void App::onAttendanceRequest(uint32_t nowMs) {
  result_ = deps_.attendance.perform(nowMs);

  if (result_.status == ScanStatus::Success) {
    scanSuccess_++;
    net_.noteServerContact(nowMs);
    deps_.attendance.finish(nowMs);
    deps_.rfid.releaseCard();
    deps_.display.showResult(result_);
    deps_.led.setMode(LedMode::Online, nowMs);
    deps_.led.flash(LedMode::SuccessFlash, 1500, nowMs);
    deps_.buzzer.play(BuzzerPattern::AttendanceOk, nowMs);
    resultShownAt_ = nowMs;
    dropLinkAfterResult_ = false;
    PSK_LOG_INFO("Absensi berhasil: %s", result_.memberName);
    enter(AppState::ATTENDANCE_RESULT, nowMs);
    return;
  }

  if (deps_.attendance.shouldRetry(result_)) {
    // Unknown outcome: retry the SAME transaction id once. If it still
    // fails, we report "unknown" and record nothing locally.
    retries_++;
    PSK_LOG_WARN("Scan timeout, retry tx %s", deps_.attendance.transactionId());
    return;
  }

  scanFailure_++;
  deps_.attendance.finish(nowMs);
  deps_.rfid.releaseCard();

  const bool linkProblem =
      result_.status == ScanStatus::Timeout ||
      result_.status == ScanStatus::Offline ||
      result_.status == ScanStatus::ServerError ||
      result_.status == ScanStatus::InvalidDevice ||
      result_.status == ScanStatus::DeviceInactive;

  if (linkProblem) {
    net_.noteTransportFailure(nowMs);
  } else {
    // A definite answer proves the link is healthy (unknown card,
    // inactive member, duplicate attendance, policy rejection).
    net_.noteServerContact(nowMs);
  }
  if (result_.status == ScanStatus::InvalidDevice ||
      result_.status == ScanStatus::DeviceInactive) {
    deviceVerified_ = false;
  }

  deps_.display.showResult(result_);
  deps_.led.flash(LedMode::ErrorFlash, 1200, nowMs);
  deps_.buzzer.play(BuzzerPattern::Rejected, nowMs);
  resultShownAt_ = nowMs;
  dropLinkAfterResult_ = linkProblem;
  enter(AppState::ATTENDANCE_RESULT, nowMs);
}

// ---------------------------------------------------------------------
//  ATTENDANCE_RESULT
// ---------------------------------------------------------------------
void App::onAttendanceResult(uint32_t nowMs) {
  if ((uint32_t)(nowMs - resultShownAt_) < RESULT_DISPLAY_MS) return;

  deps_.led.setMode(LedMode::Online, nowMs);
  if (dropLinkAfterResult_) {
    dropLinkAfterResult_ = false;
    // Show the "unknown outcome" screen for its full duration, THEN drop
    // into recovery. Recovering mid-display would hide the warning the
    // user needs to see; the extra few seconds cost nothing because no
    // attendance can be recorded while we are not in STANDBY anyway.
    const uint32_t shownFor = (uint32_t)(nowMs - resultShownAt_);
    if (shownFor < RESULT_DISPLAY_MS) return;
    goOffline(nowMs, "Koneksi bermasalah", false);
    return;
  }
  enter(AppState::STANDBY, nowMs);
  nextStandbyRedrawAt_ = nowMs;
}

// ---------------------------------------------------------------------
//  RECONNECT - AP+STA for max 5 minutes, then AP_MODE with retries
// ---------------------------------------------------------------------
void App::onReconnect(uint32_t nowMs) {
  deps_.led.setMode(LedMode::Offline, nowMs);
  if (!provisioningActive_) startProvisioning(nowMs);

  const WifiState ws = deps_.wifi.staState();
  net_.noteWifi(nowMs, ws == WifiState::Connected);

  // Retry the stored Wi-Fi with spacing, without blocking. A fresh
  // connectSta() is issued when the driver is idle/failed, or when the
  // current attempt has outlived the association timeout (some cores
  // keep reporting WL_IDLE_STATUS forever, which would otherwise stall
  // reconnection indefinitely).
  const bool attemptStale =
      ws == WifiState::Connecting &&
      (uint32_t)(nowMs - attemptStartedAt_) >= WIFI_CONNECT_TIMEOUT_MS;
  // Retry on Idle, Failed, and stale Connecting. Skipping Failed would
  // be fatal: WL_NO_SSID_AVAIL / WL_CONNECT_FAILED map to Failed, so the
  // device would sit on a dead association attempt for the whole window.
  const bool needsRetry =
      ws == WifiState::Idle || ws == WifiState::Failed || attemptStale;
  if (lastReconnectAttemptAt_ == 0 ||
      (uint32_t)(nowMs - lastReconnectAttemptAt_) >= kReconnectRetryMs) {
    lastReconnectAttemptAt_ = nowMs;
    if (needsRetry) {
      beginWifiAttempt(nowMs, /*redraw=*/false);
    }
  }

  // Server probe: health is the ONLY proof of being online. A dedicated
  // timestamp is used because lastContactMs_ only advances on SUCCESS -
  // keying the throttle off it would re-probe every tick while the VPS
  // is down, hammering the server for the whole reconnect window.
  if (ws == WifiState::Connected &&
      (lastProbeAt_ == 0 || (uint32_t)(nowMs - lastProbeAt_) >= kReconnectProbeMs)) {
    lastProbeAt_ = nowMs;
    if (!deps_.platform.clockReady()) deps_.platform.ensureClockSynced();
    const HealthInfo info = deps_.api.checkHealth(nowMs, true);
    if (info.status == HealthStatus::Ok) {
      goOnline(nowMs, info.deviceName);
      return;
    }
    if (info.status == HealthStatus::Invalid ||
        info.status == HealthStatus::Inactive) {
      deps_.display.showDeviceInvalid(info.message);
      startProvisioning(nowMs);
      net_.enterApFallback(nowMs);
      enter(AppState::AP_MODE, nowMs);
      return;
    }
  }

  if ((int32_t)(nowMs - nextTroubleRedrawAt_) >= 0) {
    nextTroubleRedrawAt_ = nowMs + 1000;
    redrawTrouble(nowMs);
  }

  // After the 5 minute window: AP mode, keeping background retries.
  if (net_.reconnectExpired(nowMs)) {
    net_.enterApFallback(nowMs);
    deps_.buzzer.play(BuzzerPattern::ConfigMode, nowMs);
    PSK_LOG_WARN("5 menit tanpa koneksi, masuk mode AP");
    enter(AppState::AP_MODE, nowMs);
  }
}

void App::redrawTrouble(uint32_t nowMs) {
  const uint32_t remaining = net_.reconnectRemainingSec(nowMs);
  deps_.display.showConnectionTrouble(troubleDetail_, connectAttempts_, remaining);
}

// ---------------------------------------------------------------------
//  AP_MODE
// ---------------------------------------------------------------------
void App::startProvisioning(uint32_t nowMs) {
  (void)nowMs;
  if (provisioningActive_) return;

  snprintf(apSsid_, sizeof(apSsid_), "%s%04X", AP_SSID_PREFIX,
           (unsigned)(deps_.platform.chipId16() & 0xFFFFU));
  const char *password = settings_.apPassword[0] ? settings_.apPassword : nullptr;
  if (!deps_.provisioning.begin(apSsid_, password)) {
    PSK_LOG_ERROR("Gagal menjalankan portal konfigurasi");
    return;
  }
  deps_.wifi.startAp(apSsid_, password);
  provisioningActive_ = true;
  deps_.led.setMode(LedMode::ConfigAp, nowMs);
  PSK_LOG_INFO("AP mode aktif: %s", apSsid_);
}

void App::stopProvisioning() {
  if (!provisioningActive_) return;
  deps_.provisioning.end();
  deps_.wifi.stopAp();
  provisioningActive_ = false;
}

void App::serviceProvisioning(uint32_t nowMs) {
  if (!provisioningActive_) return;
  deps_.provisioning.handle();

  // A verification in progress owns the radio and the settings copy;
  // keep the portal alive but do not accept another submission.
  if (verifyPhase_ != VerifyPhase::Idle) {
    advanceVerification(nowMs);
    return;
  }

  Settings candidate;
  if (!deps_.provisioning.takePendingSubmission(candidate)) return;
  beginVerification(candidate, nowMs);
}

// ---------------------------------------------------------------------
//  Configuration verification (fully non-blocking)
// ---------------------------------------------------------------------
//  The submitted configuration is only adopted after:
//    1. Wi-Fi associates with the new credentials, and
//    2. /api/v1/device/health validates the new Device ID/Token/URL.
//  Until both pass, the previous configuration stays in NVS untouched.
//  The portal keeps serving HTTP throughout, so the browser's status
//  page does not stall while we wait.
// ---------------------------------------------------------------------
void App::beginVerification(const Settings &candidate, uint32_t nowMs) {
  if (candidate.ssid[0] == '\0' || candidate.serverUrl[0] == '\0' ||
      candidate.deviceId[0] == '\0' || candidate.deviceToken[0] == '\0' ||
      !isHttpUrl(candidate.serverUrl)) {
    deps_.provisioning.setVerificationResult(
        false, "Data tidak lengkap atau URL server tidak valid.");
    return;
  }

  verifyBackup_ = settings_;
  verifyCandidate_ = candidate;
  // Carry over the AP password so the setup network keeps its password.
  if (verifyCandidate_.apPassword[0] == '\0') {
    copyStr(verifyCandidate_.apPassword, sizeof(verifyCandidate_.apPassword),
            verifyBackup_.apPassword);
  }
  settings_ = verifyCandidate_;  // RAM only from here on
  verifyPhase_ = VerifyPhase::Connecting;
  verifyStartedAt_ = nowMs;
  verifyHealthAt_ = 0;
  verifyHealthTried_ = false;

  deps_.wifi.connectSta(verifyCandidate_.ssid, verifyCandidate_.password);
  PSK_LOG_INFO("Verifikasi konfigurasi baru dimulai");
}

void App::advanceVerification(uint32_t nowMs) {
  if (verifyPhase_ == VerifyPhase::Idle) return;

  if (verifyPhase_ == VerifyPhase::Connecting) {
    const WifiState ws = deps_.wifi.staState();
    if (ws == WifiState::Connected) {
      verifyPhase_ = VerifyPhase::Health;
      verifyHealthAt_ = nowMs;
      return;
    }
    if (ws == WifiState::Failed ||
        (uint32_t)(nowMs - verifyStartedAt_) >= WIFI_CONNECT_TIMEOUT_MS) {
      finishVerification(false, nowMs);
    }
    return;
  }

  if (verifyPhase_ == VerifyPhase::Health) {
    // Give the link a moment to settle, then probe once (retry once).
    if ((uint32_t)(nowMs - verifyHealthAt_) < 500) return;
    if (isHttpsUrl(verifyCandidate_.serverUrl) && !deps_.platform.clockReady()) {
      deps_.platform.ensureClockSynced();
    }
    const HealthInfo info = deps_.api.checkHealth(nowMs, true);
    if (info.status == HealthStatus::Ok) {
      copyStr(deviceName_, sizeof(deviceName_), info.deviceName);
      finishVerification(true, nowMs);
      return;
    }
    if (info.status == HealthStatus::Invalid || info.status == HealthStatus::Inactive) {
      finishVerification(false, nowMs);  // credentials rejected - final
      return;
    }
    if (verifyHealthTried_ ||
        (uint32_t)(nowMs - verifyStartedAt_) >= WIFI_CONNECT_TIMEOUT_MS) {
      finishVerification(false, nowMs);
      return;
    }
    verifyHealthTried_ = true;
    verifyHealthAt_ = nowMs;  // allow one more probe after 500 ms
  }
}

void App::finishVerification(bool ok, uint32_t nowMs) {
  verifyPhase_ = VerifyPhase::Idle;

  if (ok) {
    copyStr(provisionedName_, sizeof(provisionedName_), deviceName_);
    // Persist LAST: only a proven configuration replaces the old one.
    if (!deps_.store.save(settings_)) {
      PSK_LOG_ERROR("NVS save gagal, konfigurasi tetap di RAM");
    }
    // Publish the outcome BEFORE the portal is torn down: the browser is
    // still polling /status and must be able to read "success" and stop
    // showing the spinner.
    deps_.provisioning.setVerificationResult(
        true, "Berhasil! Perangkat terhubung ke server. Halaman ini boleh ditutup.");
    deps_.provisioning.handle();
    goOnline(nowMs, deviceName_);
    // goOnline() stops the portal only if it is no longer needed; here we
    // keep it alive for a short grace period so the page can display the
    // result, then the next tick closes it (see portalGraceUntil_).
    portalGraceUntil_ = nowMs + kPortalGraceMs;
    return;
  }

  // Roll back to the previous working configuration.
  settings_ = verifyBackup_;
  if (verifyBackup_.hasWifiAndServer()) {
    deps_.wifi.connectSta(verifyBackup_.ssid, verifyBackup_.password);
  }
  deps_.provisioning.setVerificationResult(
      false,
      "GAGAL: perangkat tidak bisa terhubung/divalidasi server. "
      "Konfigurasi lama tetap dipakai.");
  PSK_LOG_WARN("Konfigurasi baru gagal diverifikasi, konfigurasi lama dipulihkan");
}

void App::onApMode(uint32_t nowMs) {
  if (!provisioningActive_) startProvisioning(nowMs);
  deps_.led.setMode(LedMode::ConfigAp, nowMs);

  if (!net_.apFallbackActive()) net_.enterApFallback(nowMs);

  if ((int32_t)(nowMs - nextTroubleRedrawAt_) >= 0) {
    nextTroubleRedrawAt_ = nowMs + 1000;
    deps_.display.showConfigAp(apSsid_, deps_.provisioning.apIp(),
                               settings_.apPassword);
  }

  // AP+STA: while the portal serves the owner's phone, the stored
  // configuration keeps being retried so a network recovery brings the
  // device back to standby automatically.
  retryStoredConfig(nowMs);
}

void App::retryStoredConfig(uint32_t nowMs) {
  if (!settings_.hasWifiAndServer()) return;

  const WifiState ws = deps_.wifi.staState();
  if (ws != WifiState::Connected) {
    // (Re)issue a join attempt with spacing; connectSta is non-blocking
    // so the portal keeps being served.
    if (lastReconnectAttemptAt_ == 0 ||
        (uint32_t)(nowMs - lastReconnectAttemptAt_) >= kReconnectRetryMs) {
      lastReconnectAttemptAt_ = nowMs;
      PSK_LOG_INFO("AP mode: mencoba konfigurasi tersimpan");
      deps_.wifi.connectSta(settings_.ssid, settings_.password);
    }
    return;
  }

  // Associated: prove the server path at a modest cadence, plus right
  // after a successful (re)association.
  const bool firstProbe = net_.lastContactMs() == 0 ||
                          lastReconnectAttemptAt_ == 0;
  if (!firstProbe &&
      (uint32_t)(nowMs - net_.lastContactMs()) < kReconnectProbeMs) {
    return;
  }
  lastReconnectAttemptAt_ = nowMs;

  if (!deps_.platform.clockReady()) deps_.platform.ensureClockSynced();
  const HealthInfo info = deps_.api.checkHealth(nowMs, true);
  if (info.status == HealthStatus::Ok) {
    goOnline(nowMs, info.deviceName);
    return;
  }
  if (info.status == HealthStatus::Invalid ||
      info.status == HealthStatus::Inactive) {
    deps_.display.showDeviceInvalid(info.message);
  }
}

// ---------------------------------------------------------------------
//  ERROR
// ---------------------------------------------------------------------
void App::onError(uint32_t nowMs) {
  deps_.led.setMode(LedMode::ErrorFlash, nowMs);
  // Reboot after 5 s: boot re-initialises the RC522 and re-runs self
  // tests. Avoids a fast hot-boot loop.
  if ((uint32_t)(nowMs - stateSince_) >= 5000U) {
    deps_.platform.restartDevice();
  }
}

}  // namespace psk
