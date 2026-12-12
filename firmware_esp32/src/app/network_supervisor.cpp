// =====================================================================
//  network_supervisor.cpp
// =====================================================================
#include "app/network_supervisor.h"

#include "core/time_util.h"

namespace psk {

namespace {
constexpr uint32_t kNoContactSentinel = 0xFFFFFFFFu;
}  // namespace

void NetworkSupervisor::begin(uint32_t nowMs) {
  phase_ = LinkPhase::Idle;
  lastContactMs_ = nowMs;
  everContacted_ = false;
  associated_ = false;
  consecutiveFailures_ = 0;
  reconnectSince_ = nowMs;
  apModeSince_ = kNoContactSentinel;
  nextApRetry_ = nowMs;
}

void NetworkSupervisor::setConfig(const Config &cfg) { cfg_ = cfg; }

void NetworkSupervisor::noteServerContact(uint32_t nowMs) {
  lastContactMs_ = nowMs;
  everContacted_ = true;
  consecutiveFailures_ = 0;
  if (phase_ == LinkPhase::Idle || phase_ == LinkPhase::WifiUp ||
      phase_ == LinkPhase::Troubled) {
    phase_ = LinkPhase::Online;
  }
}

void NetworkSupervisor::noteTransportFailure(uint32_t nowMs) {
  (void)nowMs;
  if (consecutiveFailures_ < 0xFFFFFFFFu) consecutiveFailures_++;
  if (phase_ == LinkPhase::Online) phase_ = LinkPhase::WifiUp;
}

void NetworkSupervisor::noteWifi(uint32_t nowMs, bool associated) {
  (void)nowMs;
  associated_ = associated;
  if (!associated_) {
    consecutiveFailures_++;
    if (phase_ == LinkPhase::Online) phase_ = LinkPhase::WifiUp;
  }
}

bool NetworkSupervisor::online(uint32_t nowMs) const {
  if (!everContacted_) return false;
  if (!associated_) return false;
  return !elapsed(nowMs, lastContactMs_, cfg_.offlineAfterMs);
}

void NetworkSupervisor::enterReconnect(uint32_t nowMs) {
  reconnectSince_ = nowMs;
  if (phase_ != LinkPhase::ApFallback) phase_ = LinkPhase::Troubled;
}

void NetworkSupervisor::leaveReconnect(uint32_t nowMs) {
  (void)nowMs;
  if (phase_ == LinkPhase::Troubled) phase_ = LinkPhase::WifiUp;
}

bool NetworkSupervisor::reconnectExpired(uint32_t nowMs) const {
  return elapsed(nowMs, reconnectSince_, cfg_.reconnectWindowMs);
}

uint32_t NetworkSupervisor::reconnectRemainingSec(uint32_t nowMs) const {
  if (elapsed(nowMs, reconnectSince_, cfg_.reconnectWindowMs)) return 0;
  return (cfg_.reconnectWindowMs - (uint32_t)(nowMs - reconnectSince_)) / 1000U;
}

void NetworkSupervisor::enterApFallback(uint32_t nowMs) {
  phase_ = LinkPhase::ApFallback;
  apModeSince_ = nowMs;
  nextApRetry_ = nowMs + cfg_.apRetryMs;
}

void NetworkSupervisor::leaveApFallback() {
  if (phase_ == LinkPhase::ApFallback) phase_ = LinkPhase::Idle;
  apModeSince_ = kNoContactSentinel;
}

bool NetworkSupervisor::apRetryDue(uint32_t nowMs) {
  if (phase_ != LinkPhase::ApFallback) return false;
  return (int32_t)(nowMs - nextApRetry_) >= 0;
}

void NetworkSupervisor::markApRetryDone(uint32_t nowMs) {
  nextApRetry_ = nowMs + cfg_.apRetryMs;
}

}  // namespace psk
