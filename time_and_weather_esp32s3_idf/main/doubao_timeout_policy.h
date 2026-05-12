#pragma once

#include <stdint.h>

namespace app {

inline uint32_t webSocketReadTimeoutMs(bool handshakeComplete,
                                       uint32_t handshakeTimeoutMs,
                                       uint32_t steadyStateTimeoutMs) {
  return handshakeComplete ? steadyStateTimeoutMs : handshakeTimeoutMs;
}

}  // namespace app
