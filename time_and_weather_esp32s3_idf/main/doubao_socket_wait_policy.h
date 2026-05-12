#pragma once

#include <cstdint>

namespace app {

inline bool shouldDelaySocketClose(bool responseInFlight,
                                   bool playbackFinishedPending,
                                   uint32_t disconnectStartedMs,
                                   uint32_t nowMs,
                                   uint32_t graceMs) {
  if (!responseInFlight || playbackFinishedPending) {
    return false;
  }

  if (disconnectStartedMs == 0) {
    return true;
  }

  return nowMs >= disconnectStartedMs && (nowMs - disconnectStartedMs) < graceMs;
}

}  // namespace app
