#pragma once

#include <cstddef>
#include <cstdint>

namespace app {

constexpr int kVoiceI2sMicDataPin = 15;
constexpr int kVoiceI2sBclkPin = 16;
constexpr int kVoiceI2sWsPin = 17;
constexpr int kVoiceI2sAmpDataPin = 18;
constexpr uint32_t kVoiceI2sBusSampleRate = 16000;
constexpr size_t kVoiceI2sBusBytesPerSlot = 4;
constexpr size_t kVoiceI2sBusChannelCount = 2;
// Board bring-up shows the SPH0645 microphone data is on the first stereo slot
// on the shared I2S bus, so voice capture reads slot 0 by default.
constexpr size_t kVoiceMicBusSlotIndex = 0;
constexpr size_t kVoiceI2sBusFrameBytes =
    kVoiceI2sBusBytesPerSlot * kVoiceI2sBusChannelCount;
// SPH0645 capture on ESP32-class I2S can appear left-shifted by one bit,
// so we compensate in software before feeding AFE/WakeNet.
constexpr int kVoiceMicSampleRightShiftBits = 1;
constexpr uint32_t kVoiceInputSampleRate = 16000;
constexpr uint32_t kVoiceOutputSampleRate = 24000;
constexpr char kWakeWordModelName[] = "wn9_xiaosurou_tts2";

}  // namespace app
