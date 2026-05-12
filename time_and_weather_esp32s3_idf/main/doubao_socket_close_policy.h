#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace app {

inline bool shouldPreservePlaybackOnSocketClose(bool playbackStartedPending,
                                                bool playbackFinishedPending,
                                                const std::vector<int16_t>& playbackPcm16,
                                                size_t playbackReadOffset) {
  return playbackStartedPending || playbackFinishedPending || playbackReadOffset < playbackPcm16.size();
}

inline void resetPlaybackStateForRuntimeReset(bool preservePlayback,
                                              bool& playbackStartedPending,
                                              bool& playbackFinishedPending,
                                              std::vector<int16_t>& playbackPcm16,
                                              size_t& playbackReadOffset) {
  if (preservePlayback) {
    playbackReadOffset = std::min(playbackReadOffset, playbackPcm16.size());
    return;
  }

  playbackStartedPending = false;
  playbackFinishedPending = false;
  playbackPcm16.clear();
  playbackReadOffset = 0;
}

inline void finalizePlaybackStateForSocketClose(bool& playbackStartedPending,
                                                bool& playbackFinishedPending,
                                                std::vector<int16_t>& playbackPcm16,
                                                size_t& playbackReadOffset) {
  if (!shouldPreservePlaybackOnSocketClose(playbackStartedPending,
                                           playbackFinishedPending,
                                           playbackPcm16,
                                           playbackReadOffset)) {
    resetPlaybackStateForRuntimeReset(false,
                                      playbackStartedPending,
                                      playbackFinishedPending,
                                      playbackPcm16,
                                      playbackReadOffset);
    return;
  }

  playbackReadOffset = std::min(playbackReadOffset, playbackPcm16.size());
  playbackFinishedPending = true;
}

}  // namespace app
