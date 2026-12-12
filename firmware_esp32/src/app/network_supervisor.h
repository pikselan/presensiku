// =====================================================================
//  network_supervisor.h - "is this device really online?" logic
// =====================================================================
//  A connected Wi-Fi link is NOT enough. The device is only considered
//  ONLINE when the server answers a health/heartbeat/scan request
//  successfully, and it is considered OFFLINE after 180 s without any
//  successful server communication.
//
//  The supervisor also owns the 5-minute reconnect window bookkeeping
//  and decides when to fall back to AP mode.
// =====================================================================
#pragma once

#include <cstdint>

#include "config.h"
#include "core/api.h"

namespace psk {

enum class LinkPhase : uint8_t {
  Idle,          // nothing attempted yet
  WifiUp,        // STA associated but server not proven
  Online,        // health/heartbeat/scan succeeded recently
  Troubled,      // reconnect in progress (< 5 min)
  ApFallback     // AP mode, still retrying the stored credentials
};

class NetworkSupervisor {
 public:
  struct Config {
    uint32_t offlineAfterMs = OFFLINE_AFTER_MS;
    uint32_t reconnectWindowMs = RECONNECT_WINDOW_MS;
    uint32_t apRetryMs = AP_RETRY_INTERVAL_MS;
  };

  void begin(uint32_t nowMs);
  void setConfig(const Config &cfg);

  // Called whenever the server gave a definitive answer (even a
  // rejection) - i.e. the network path works.
  void noteServerContact(uint32_t nowMs);

  // Called when a request failed at the transport level.
  void noteTransportFailure(uint32_t nowMs);

  // Wi-Fi association change.
  void noteWifi(uint32_t nowMs, bool associated);

  // True only while a recent server contact exists.
  bool online(uint32_t nowMs) const;

  // True while we should refuse scans (no proven server path).
  bool mustRefuseScans(uint32_t nowMs) const { return !online(nowMs); }

  // Milestone timestamps.
  void enterReconnect(uint32_t nowMs);
  void leaveReconnect(uint32_t nowMs);
  bool reconnectExpired(uint32_t nowMs) const;
  uint32_t reconnectRemainingSec(uint32_t nowMs) const;

  void enterApFallback(uint32_t nowMs);
  void leaveApFallback();
  bool apFallbackActive() const { return phase_ == LinkPhase::ApFallback; }
  bool apRetryDue(uint32_t nowMs);
  void markApRetryDone(uint32_t nowMs);

  LinkPhase phase() const { return phase_; }
  uint32_t lastContactMs() const { return lastContactMs_; }
  bool hasContact() const { return everContacted_; }
  uint32_t consecutiveFailures() const { return consecutiveFailures_; }

 private:
  Config cfg_{};
  LinkPhase phase_ = LinkPhase::Idle;
  uint32_t lastContactMs_ = 0;
  bool everContacted_ = false;
  bool associated_ = false;
  uint32_t consecutiveFailures_ = 0;

  uint32_t reconnectSince_ = 0;
  uint32_t apModeSince_ = 0;
  uint32_t nextApRetry_ = 0;
};

}  // namespace psk
