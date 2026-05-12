#include "../../main/doubao_socket_close_policy.h"

#include <cassert>
#include <cstdint>
#include <vector>

int main() {
  bool playbackStartedPending = true;
  bool playbackFinishedPending = false;
  std::vector<int16_t> playbackPcm16 = {100, 200, 300, 400};
  size_t playbackReadOffset = 1;

  assert(app::shouldPreservePlaybackOnSocketClose(playbackStartedPending,
                                                  playbackFinishedPending,
                                                  playbackPcm16,
                                                  playbackReadOffset));

  app::resetPlaybackStateForRuntimeReset(true,
                                         playbackStartedPending,
                                         playbackFinishedPending,
                                         playbackPcm16,
                                         playbackReadOffset);
  assert(playbackStartedPending);
  assert(!playbackFinishedPending);
  assert(playbackPcm16.size() == 4);
  assert(playbackReadOffset == 1);

  app::finalizePlaybackStateForSocketClose(playbackStartedPending,
                                           playbackFinishedPending,
                                           playbackPcm16,
                                           playbackReadOffset);
  assert(playbackStartedPending);
  assert(playbackFinishedPending);
  assert(playbackPcm16.size() == 4);
  assert(playbackReadOffset == 1);

  app::resetPlaybackStateForRuntimeReset(false,
                                         playbackStartedPending,
                                         playbackFinishedPending,
                                         playbackPcm16,
                                         playbackReadOffset);
  assert(!playbackStartedPending);
  assert(!playbackFinishedPending);
  assert(playbackPcm16.empty());
  assert(playbackReadOffset == 0);

  return 0;
}
