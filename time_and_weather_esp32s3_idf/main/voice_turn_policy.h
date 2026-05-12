#pragma once

namespace app {

struct WakeFollowupGate {
  bool followupReady = true;
  unsigned long ignoreUntilMs = 0;
};

inline void armWakeFollowupGate(WakeFollowupGate& gate, unsigned long nowMs, unsigned long ignoreWindowMs) {
  gate.followupReady = false;
  gate.ignoreUntilMs = nowMs + ignoreWindowMs;
}

inline void observeWakeFollowupGate(WakeFollowupGate& gate, unsigned long nowMs) {
  if (gate.followupReady) {
    return;
  }
  if (nowMs >= gate.ignoreUntilMs) {
    gate.followupReady = true;
    gate.ignoreUntilMs = 0;
  }
}

inline bool canTreatVoiceAsFollowup(const WakeFollowupGate& gate, bool voiceActive) {
  return gate.followupReady && voiceActive;
}

inline void resetWakeFollowupGate(WakeFollowupGate& gate) {
  gate.followupReady = true;
  gate.ignoreUntilMs = 0;
}

}  // namespace app
