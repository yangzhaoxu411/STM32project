#pragma once

#include <string>

namespace app {

enum class VoiceState {
  Idle,
  WakeDetected,
  ListeningSingle,
  ListeningChat,
  Thinking,
  Speaking,
  Interrupted,
  Error,
};

enum class VoiceMode {
  Unknown,
  SingleTurn,
  Chat,
};

enum class VoiceSource {
  None,
  WakeWord,
  Uart,
  System,
};

enum class VoiceEventType {
  WakeWordDetected,
  StartSingleTurn,
  StartChat,
  UserTurnFinished,
  TtsStarted,
  TtsFinished,
  Abort,
  Fault,
};

struct VoiceEvent {
  VoiceEventType type;
  VoiceMode mode;
  VoiceSource source;
  std::string status;

  explicit VoiceEvent(VoiceEventType type_ = VoiceEventType::WakeWordDetected,
                      VoiceMode mode_ = VoiceMode::Unknown,
                      VoiceSource source_ = VoiceSource::None,
                      std::string status_ = {})
      : type(type_), mode(mode_), source(source_), status(status_) {}
};

struct VoiceRuntime {
  VoiceState state = VoiceState::Idle;
  VoiceMode mode = VoiceMode::Unknown;
  VoiceSource source = VoiceSource::None;
  bool sessionActive = false;
  bool chatActive = false;
  std::string status;
};

}  // namespace app
