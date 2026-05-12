#include "../../main/voice_state.h"

#include <cassert>

int main() {
  app::VoiceRuntime runtime = app::makeDefaultVoiceRuntime();
  assert(runtime.state == app::VoiceState::Idle);
  assert(runtime.mode == app::VoiceMode::Unknown);
  assert(runtime.source == app::VoiceSource::None);
  assert(!runtime.sessionActive);
  assert(!runtime.chatActive);
  assert(runtime.status.empty());
  assert(std::string(app::voiceStateText(app::VoiceState::Speaking)) == "Speaking");
  assert(std::string(app::voiceStateWireText(app::VoiceState::ListeningChat)) ==
         "listening_chat");
  assert(std::string(app::voiceModeWireText(app::VoiceMode::Chat)) == "chat");
  assert(std::string(app::voiceSourceWireText(app::VoiceSource::System)) == "system");
  assert(std::string(app::voiceStateWireText(static_cast<app::VoiceState>(999))) ==
         "invalid");

  app::applyVoiceEvent(runtime, app::VoiceEvent(app::VoiceEventType::WakeWordDetected));
  assert(runtime.state == app::VoiceState::WakeDetected);
  assert(runtime.mode == app::VoiceMode::SingleTurn);
  assert(runtime.source == app::VoiceSource::WakeWord);
  assert(runtime.sessionActive);
  assert(!runtime.chatActive);

  app::applyVoiceEvent(runtime, app::VoiceEvent(app::VoiceEventType::TtsFinished));
  assert(runtime.state == app::VoiceState::Idle);
  assert(runtime.mode == app::VoiceMode::Unknown);
  assert(runtime.source == app::VoiceSource::None);
  assert(!runtime.sessionActive);
  assert(!runtime.chatActive);

  app::applyVoiceEvent(runtime, app::VoiceEvent(app::VoiceEventType::UserTurnFinished));
  assert(runtime.state == app::VoiceState::Idle);
  assert(runtime.mode == app::VoiceMode::Unknown);
  assert(runtime.source == app::VoiceSource::None);

  app::applyVoiceEvent(runtime, app::VoiceEvent(app::VoiceEventType::TtsStarted));
  assert(runtime.state == app::VoiceState::Idle);

  app::applyVoiceEvent(runtime, app::VoiceEvent(app::VoiceEventType::StartChat,
                                                app::VoiceMode::Chat,
                                                app::VoiceSource::None));
  assert(runtime.state == app::VoiceState::ListeningChat);
  assert(runtime.mode == app::VoiceMode::Chat);
  assert(runtime.source == app::VoiceSource::System);
  assert(runtime.sessionActive);
  assert(runtime.chatActive);

  app::applyVoiceEvent(runtime, app::VoiceEvent(app::VoiceEventType::TtsStarted));
  assert(runtime.state == app::VoiceState::Speaking);
  app::applyVoiceEvent(runtime, app::VoiceEvent(app::VoiceEventType::TtsFinished));
  assert(runtime.state == app::VoiceState::ListeningChat);

  app::VoiceRuntime inactive = app::makeDefaultVoiceRuntime();
  app::applyVoiceEvent(inactive, app::VoiceEvent(app::VoiceEventType::UserTurnFinished));
  assert(inactive.state == app::VoiceState::Idle);
  assert(inactive.mode == app::VoiceMode::Unknown);

  app::applyVoiceEvent(inactive,
                       app::VoiceEvent(app::VoiceEventType::Abort,
                                       app::VoiceMode::Unknown,
                                       app::VoiceSource::Uart));
  assert(inactive.state == app::VoiceState::Interrupted);
  assert(inactive.source == app::VoiceSource::Uart);
  assert(!inactive.sessionActive);
  assert(!inactive.chatActive);

  return 0;
}
