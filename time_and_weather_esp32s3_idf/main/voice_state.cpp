#include "voice_state.h"

namespace app {

VoiceRuntime makeDefaultVoiceRuntime() {
  return VoiceRuntime{};
}

namespace {

void clearRuntimeForIdle(VoiceRuntime& runtime) {
  runtime.state = VoiceState::Idle;
  runtime.mode = VoiceMode::Unknown;
  runtime.source = VoiceSource::None;
  runtime.sessionActive = false;
  runtime.chatActive = false;
}

VoiceSource resolveActiveSource(const VoiceRuntime& runtime, VoiceSource source) {
  if (source != VoiceSource::None) {
    return source;
  }
  if (runtime.source != VoiceSource::None) {
    return runtime.source;
  }
  return VoiceSource::System;
}

}  // namespace

void applyVoiceEvent(VoiceRuntime& runtime, const VoiceEvent& event) {
  switch (event.type) {
    case VoiceEventType::WakeWordDetected:
      runtime.state = VoiceState::WakeDetected;
      runtime.mode = VoiceMode::SingleTurn;
      runtime.source = VoiceSource::WakeWord;
      runtime.sessionActive = true;
      runtime.chatActive = false;
      runtime.status.clear();
      break;
    case VoiceEventType::StartSingleTurn:
      runtime.state = VoiceState::ListeningSingle;
      runtime.mode = VoiceMode::SingleTurn;
      runtime.source = resolveActiveSource(runtime, event.source);
      runtime.sessionActive = true;
      runtime.chatActive = false;
      runtime.status.clear();
      break;
    case VoiceEventType::StartChat:
      runtime.state = VoiceState::ListeningChat;
      runtime.mode = VoiceMode::Chat;
      runtime.source = resolveActiveSource(runtime, event.source);
      runtime.sessionActive = true;
      runtime.chatActive = true;
      runtime.status.clear();
      break;
    case VoiceEventType::UserTurnFinished:
      if (!runtime.sessionActive) {
        break;
      }
      runtime.state = VoiceState::Thinking;
      runtime.status.clear();
      break;
    case VoiceEventType::TtsStarted:
      if (!runtime.sessionActive) {
        break;
      }
      runtime.state = VoiceState::Speaking;
      runtime.status.clear();
      break;
    case VoiceEventType::TtsFinished:
      if (!runtime.sessionActive) {
        break;
      }
      if (runtime.chatActive) {
        runtime.state = VoiceState::ListeningChat;
        runtime.mode = VoiceMode::Chat;
        runtime.sessionActive = true;
        runtime.source = resolveActiveSource(runtime, event.source);
      } else {
        clearRuntimeForIdle(runtime);
      }
      runtime.status.clear();
      break;
    case VoiceEventType::Abort:
      runtime.state = VoiceState::Interrupted;
      runtime.source = resolveActiveSource(runtime, event.source);
      runtime.sessionActive = false;
      runtime.chatActive = false;
      runtime.status.clear();
      break;
    case VoiceEventType::Fault:
      runtime.state = VoiceState::Error;
      runtime.source = resolveActiveSource(runtime, event.source);
      runtime.sessionActive = false;
      runtime.chatActive = false;
      runtime.status = event.status;
      break;
  }
}

const char* voiceStateText(VoiceState state) {
  switch (state) {
    case VoiceState::Idle:
      return "Idle";
    case VoiceState::WakeDetected:
      return "WakeDetected";
    case VoiceState::ListeningSingle:
      return "ListeningSingle";
    case VoiceState::ListeningChat:
      return "ListeningChat";
    case VoiceState::Thinking:
      return "Thinking";
    case VoiceState::Speaking:
      return "Speaking";
    case VoiceState::Interrupted:
      return "Interrupted";
    case VoiceState::Error:
      return "Error";
  }
  return "Invalid";
}

const char* voiceStateWireText(VoiceState state) {
  switch (state) {
    case VoiceState::Idle:
      return "idle";
    case VoiceState::WakeDetected:
      return "wake_detected";
    case VoiceState::ListeningSingle:
      return "listening_single";
    case VoiceState::ListeningChat:
      return "listening_chat";
    case VoiceState::Thinking:
      return "thinking";
    case VoiceState::Speaking:
      return "speaking";
    case VoiceState::Interrupted:
      return "interrupted";
    case VoiceState::Error:
      return "error";
  }
  return "invalid";
}

const char* voiceModeText(VoiceMode mode) {
  switch (mode) {
    case VoiceMode::Unknown:
      return "Unknown";
    case VoiceMode::SingleTurn:
      return "SingleTurn";
    case VoiceMode::Chat:
      return "Chat";
  }
  return "Invalid";
}

const char* voiceModeWireText(VoiceMode mode) {
  switch (mode) {
    case VoiceMode::Unknown:
      return "unknown";
    case VoiceMode::SingleTurn:
      return "single";
    case VoiceMode::Chat:
      return "chat";
  }
  return "invalid";
}

const char* voiceSourceText(VoiceSource source) {
  switch (source) {
    case VoiceSource::None:
      return "None";
    case VoiceSource::WakeWord:
      return "WakeWord";
    case VoiceSource::Uart:
      return "Uart";
    case VoiceSource::System:
      return "System";
  }
  return "Invalid";
}

const char* voiceSourceWireText(VoiceSource source) {
  switch (source) {
    case VoiceSource::None:
      return "none";
    case VoiceSource::WakeWord:
      return "wake";
    case VoiceSource::Uart:
      return "uart";
    case VoiceSource::System:
      return "system";
  }
  return "invalid";
}

}  // namespace app
