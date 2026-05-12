#include "../../main/esp_sr_frontend.h"
#include "../../main/voice_hub.h"
#include "../../main/voice_state.h"

#include <cstdint>
#include <iostream>

namespace {

void check(bool condition, const char* label) {
  if (!condition) {
    std::cerr << "CHECK FAILED: " << label << '\n';
    std::abort();
  }
}

}  // namespace

int main() {
  app::EspSrFrontend frontend;
  check(frontend.begin(), "frontend.begin");
  check(!frontend.wakeWordHit(), "frontend wakeWordHit before feed");
  check(!frontend.voiceActive(), "frontend voiceActive before feed");

  const int16_t silence[160] = {};
  check(frontend.feed(silence, sizeof(silence) / sizeof(silence[0])), "frontend.feed silence");
  check(!frontend.wakeWordHit(), "frontend wakeWordHit after silence");

  app::VoiceHub hub;
  check(hub.begin(), "hub.begin");
  check(hub.runtime().state == app::VoiceState::Idle, "hub idle after begin");

  hub.requestMode(app::VoiceMode::Chat);
  check(hub.startRequestedMode(app::VoiceSource::Uart), "hub explicit requested mode start");
  check(hub.runtime().state == app::VoiceState::ListeningChat, "hub listening chat after explicit mode start");
  check(hub.runtime().mode == app::VoiceMode::Chat, "hub mode chat after explicit mode start");
  check(hub.runtime().source == app::VoiceSource::Uart, "hub source uart after explicit mode start");
  check(hub.cloudSessionPrepared(), "hub cloud prepared when listening starts");

  const int16_t speech[160] = {120};
  check(hub.ingestMonoPcm16(speech, sizeof(speech) / sizeof(speech[0])), "hub ingest speech");
  check(hub.pendingCloudAudioBytes() > 0, "hub pending cloud audio after speech");

  for (int i = 0; i < 4; ++i) {
    check(hub.ingestMonoPcm16(silence, sizeof(silence) / sizeof(silence[0])),
          "hub ingest trailing silence");
  }
  check(hub.runtime().state == app::VoiceState::Thinking, "hub thinking after vad turn completion");

  hub.handlePlaybackStarted();
  check(hub.runtime().state == app::VoiceState::Speaking, "hub speaking after playback start");
  check(hub.playbackInterruptedCount() == 0, "interrupt count before abort");

  hub.handlePlaybackFinished();
  check(hub.runtime().state == app::VoiceState::ListeningChat, "hub returns to chat after playback finish");

  hub.handleWakeWord();
  check(hub.runtime().state == app::VoiceState::WakeDetected, "hub wake detected immediately after wake");
  check(hub.serviceOnce(), "hub service wake ack chunk 1");
  check(hub.runtime().state == app::VoiceState::Speaking, "hub speaking during wake ack");
  for (int i = 0; i < 4; ++i) {
    check(hub.serviceOnce(), "hub service wake ack completion");
  }
  check(hub.runtime().state == app::VoiceState::ListeningSingle, "hub listening single after wake ack");
  check(hub.runtime().mode == app::VoiceMode::SingleTurn, "hub mode single after wake ack");
  check(hub.runtime().source == app::VoiceSource::WakeWord, "hub source wakeword after wake ack");

  hub.interruptPlayback(app::VoiceSource::WakeWord);
  check(hub.runtime().state == app::VoiceState::Interrupted, "hub interrupted after abort");
  check(hub.playbackInterruptedCount() == 1, "interrupt count after abort");

  app::VoiceRuntime runtime = app::makeDefaultVoiceRuntime();
  app::applyVoiceEvent(runtime,
                       app::VoiceEvent(app::VoiceEventType::Fault,
                                       app::VoiceMode::SingleTurn,
                                       app::VoiceSource::System,
                                       "frontend_feed_failed"));
  check(runtime.state == app::VoiceState::Error, "fault transitions runtime to error");
  check(runtime.source == app::VoiceSource::System, "fault preserves explicit source");

  return 0;
}
