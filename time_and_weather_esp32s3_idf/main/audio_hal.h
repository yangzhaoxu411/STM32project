#pragma once

#include <cstddef>
#include <cstdint>

#include <driver/i2s_std.h>

namespace app {

using std::size_t;
using std::uint32_t;

// The physical shared I2S bus runs at 24 kHz with 32-bit stereo framing so
// the SPH0645 sees WS = BCLK / 64. Both mic capture and speaker playback use
// raw bus-native frames at this layer; later voice code extracts/downsamples
// microphone audio for ESP-SR / Doubao and formats playback frames as needed.
class AudioHal {
 public:
  bool begin();
  // Reads raw interleaved bus frames. `bytes` must stay aligned to the 8-byte
  // stereo frame shape used on the shared I2S bus.
  size_t readMic(void* dst, size_t bytes, uint32_t timeoutMs);
  // Writes raw interleaved bus frames. `bytes` must stay aligned to the 8-byte
  // stereo frame shape used on the shared I2S bus.
  size_t writeSpeaker(const void* src, size_t bytes, uint32_t timeoutMs);
  void stopPlayback();
  int32_t lastReadError() const;
  bool lastReadTimedOut() const;
  uint32_t readTimeoutCount() const;

 private:
  void reset();

  i2s_chan_handle_t rxHandle_ = nullptr;
  i2s_chan_handle_t txHandle_ = nullptr;
  bool rxEnabled_ = false;
  bool txEnabled_ = false;
  int32_t lastReadError_ = 0;
  bool lastReadTimedOut_ = false;
  uint32_t readTimeoutCount_ = 0;
};

}  // namespace app
