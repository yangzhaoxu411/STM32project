#pragma once

#include "voice_types.h"

namespace app {

VoiceRuntime makeDefaultVoiceRuntime();
void applyVoiceEvent(VoiceRuntime& runtime, const VoiceEvent& event);
const char* voiceStateText(VoiceState state);
const char* voiceStateWireText(VoiceState state);
const char* voiceModeText(VoiceMode mode);
const char* voiceModeWireText(VoiceMode mode);
const char* voiceSourceText(VoiceSource source);
const char* voiceSourceWireText(VoiceSource source);

}  // namespace app
