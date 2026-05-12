#include "../../main/voice_turn_policy.h"

#include <cassert>

int main() {
  app::WakeFollowupGate gate;

  app::armWakeFollowupGate(gate);
  assert(gate.awaitingSilence);
  assert(!gate.followupReady);

  app::observeWakeFollowupGate(gate, true);
  assert(gate.awaitingSilence);
  assert(!gate.followupReady);

  app::observeWakeFollowupGate(gate, false);
  assert(!gate.awaitingSilence);
  assert(gate.followupReady);

  app::armWakeFollowupGate(gate);
  app::observeWakeFollowupGate(gate, false);
  assert(app::canTreatVoiceAsFollowup(gate, true));
  assert(!app::canTreatVoiceAsFollowup(gate, false));

  app::resetWakeFollowupGate(gate);
  assert(!gate.awaitingSilence);
  assert(gate.followupReady);

  return 0;
}
