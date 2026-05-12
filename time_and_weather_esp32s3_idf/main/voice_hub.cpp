#include "voice_hub.h"

#include "app_config.h"
#include "doubao_chat_text_policy.h"
#include "doubao_session.h"
#include "esp_sr_frontend.h"
#include "voice_config.h"
#include "voice_state.h"
#include "voice_turn_policy.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <vector>

#if defined(ESP_PLATFORM)
#include "audio_hal.h"
#include "esp_tts.h"
#include "esp_tts_voice_xiaole.h"

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#if __has_include(<Arduino.h>)
#include <Arduino.h>
#endif
#define APP_VOICE_HUB_HAS_RTOS 1
#else
#define APP_VOICE_HUB_HAS_RTOS 0
#endif

namespace app {
namespace {

constexpr int kVoiceHubCoreId = 1;
constexpr uint32_t kVoiceHubTaskStackWords = 24576;
constexpr unsigned kVoiceHubTaskPriority = 3;
constexpr uint32_t kVoiceHubLoopDelayMs = 20;
constexpr size_t kRawBusFramesPerChunk = 240;
constexpr size_t kRawBusChunkBytes = kRawBusFramesPerChunk * kVoiceI2sBusFrameBytes;
constexpr size_t kWakeAckFramesPerChunk = 480;
constexpr size_t kWakeAckChunkBytes = kWakeAckFramesPerChunk * kVoiceI2sBusFrameBytes;
constexpr size_t kCloudPlaybackChunkSamples = 480;
constexpr size_t kLocalReplyChunkSamples = 480;
constexpr uint32_t kWakeWordRearmMs = 1500;
constexpr uint32_t kWakeFollowupIgnoreMs = 700;
constexpr uint32_t kWakeFollowupTimeoutMs = 8000;
constexpr uint32_t kWakeFollowupMaxSpeechMs = 4500;
constexpr uint32_t kFollowupSilenceCompleteMs = 1500;
constexpr uint32_t kWakeAckDrainMs = 320;
constexpr uint32_t kWakeAckMicBypassMs = 500;
constexpr uint32_t kCloudThinkingTimeoutMs = 12000;
constexpr size_t kLocalReplyMaxChars = 96;
constexpr unsigned int kLocalReplyTtsSpeed = 3;
constexpr uint32_t kDebugFeedMicBypassMs = 250;
constexpr float kDebugBeepFrequencyHz = 880.0f;
constexpr uint32_t kDebugBeepDurationMs = 240;
constexpr float kWakeAckGain = 1.0f;
constexpr int16_t kWakeAckTrimThreshold = 500;
constexpr size_t kWakeAckLeadingPaddingSamples = 160;
constexpr size_t kWakeAckTrailingSilenceSamples = 4000;
constexpr float kPi = 3.14159265358979323846f;
constexpr size_t kWakeAckHostSimulatedSamples = kRawBusFramesPerChunk * 4;

String truncateDebugText(const String& text, size_t maxLen = 48) {
  if (text.length() <= maxLen) {
    return text;
  }
  return text.substring(0, maxLen) + "...";
}

String normalizeLocalReplyText(const String& text) {
  size_t start = 0;
  while (start < text.length()) {
    const char ch = text[start];
    if (ch != ' ' && ch != '\t' && ch != '\r' && ch != '\n') {
      break;
    }
    ++start;
  }

  size_t end = text.length();
  while (end > start) {
    const char ch = text[end - 1];
    if (ch != ' ' && ch != '\t' && ch != '\r' && ch != '\n') {
      break;
    }
    --end;
  }

  String out = text.substring(start, end);
  if (out.length() > kLocalReplyMaxChars) {
    out = out.substring(0, kLocalReplyMaxChars);
  }
  return out;
}

const char* voiceInputModeForCloud() {
  return kDoubaoRealtimeInputModePushToTalk;
}

bool isListeningState(VoiceState state) {
  return state == VoiceState::ListeningSingle || state == VoiceState::ListeningChat;
}

bool canAcceptWakeWord(VoiceState state) {
  return state != VoiceState::WakeDetected && !isListeningState(state);
}

int16_t peakAbsPcm16(const int16_t* samples, size_t sampleCount) {
  int32_t peak = 0;
  for (size_t i = 0; i < sampleCount; ++i) {
    const int32_t magnitude = std::abs(static_cast<int32_t>(samples[i]));
    if (magnitude > peak) {
      peak = magnitude;
    }
  }
  return static_cast<int16_t>(std::min<int32_t>(peak, 32767));
}

struct WakeAckSpan {
  size_t startSample = 0;
  size_t endSample = 0;
  bool valid = false;
};

WakeAckSpan findWakeAckSpan(const int16_t* samples, size_t sampleCount) {
  WakeAckSpan span;
  if (samples == nullptr || sampleCount == 0) {
    return span;
  }

  size_t first = sampleCount;
  size_t last = 0;
  for (size_t i = 0; i < sampleCount; ++i) {
    if (std::abs(static_cast<int32_t>(samples[i])) >= kWakeAckTrimThreshold) {
      first = std::min(first, i);
      last = i;
    }
  }

  if (first == sampleCount) {
    return span;
  }

  span.startSample = first > kWakeAckLeadingPaddingSamples ? first - kWakeAckLeadingPaddingSamples : 0;
  span.endSample = std::min(sampleCount, last + kWakeAckTrailingSilenceSamples + 1);
  span.valid = span.endSample > span.startSample;
  return span;
}

#if APP_VOICE_HUB_HAS_RTOS
int16_t collapseBusSlotToPcm16(const uint8_t* frame, size_t slotIndex) {
  int32_t sample = 0;
  std::memcpy(&sample, frame + (slotIndex * kVoiceI2sBusBytesPerSlot), sizeof(sample));
  const int32_t pcm16 = sample >> (16 + kVoiceMicSampleRightShiftBits);
  return static_cast<int16_t>(pcm16);
}

void writePcm16ToStereoFrame(uint8_t* frame, int16_t sample) {
  const int32_t promoted = static_cast<int32_t>(sample) << 16;
  std::memcpy(frame, &promoted, sizeof(promoted));
  std::memcpy(frame + kVoiceI2sBusBytesPerSlot, &promoted, sizeof(promoted));
}

size_t encodeMonoSamplesToBusFrames(uint8_t* dst, size_t dstBytes, const int16_t* samples, size_t sampleCount) {
  if (dst == nullptr || samples == nullptr || dstBytes < kVoiceI2sBusFrameBytes) {
    return 0;
  }

  const size_t maxFrames = dstBytes / kVoiceI2sBusFrameBytes;
  const size_t frameCount = std::min(maxFrames, sampleCount);
  for (size_t i = 0; i < frameCount; ++i) {
    writePcm16ToStereoFrame(dst + (i * kVoiceI2sBusFrameBytes), samples[i]);
  }
  return frameCount * kVoiceI2sBusFrameBytes;
}

int16_t applyPcmGain(int16_t sample, float gain) {
  const int32_t amplified = static_cast<int32_t>(std::lround(static_cast<float>(sample) * gain));
  return static_cast<int16_t>(std::max<int32_t>(-32768, std::min<int32_t>(32767, amplified)));
}

void reportVoiceHubTaskCreateFailure() {
#if __has_include(<Arduino.h>)
  const String message = "ERR|task_create_failed|task=VoiceHub";
  if (Serial) {
    Serial.println(message);
  }
  if (Serial1) {
    Serial1.println(message);
  }
#endif
}

void reportVoiceHubBeginFailure() {
#if __has_include(<Arduino.h>)
  const String message = "ERR|voice_hub_begin_failed";
  if (Serial) {
    Serial.println(message);
  }
  if (Serial1) {
    Serial1.println(message);
  }
#endif
}

void emitVoiceDebugEvent(const char* phase, const String& detail = String()) {
#if __has_include(<Arduino.h>)
  if (phase == nullptr || *phase == '\0') {
    return;
  }
  String line = "EVT|AI_DEBUG|phase=";
  line += phase;
  if (!detail.isEmpty()) {
    line += "|";
    line += detail;
  }
  if (Serial) {
    Serial.println(line);
  }
  if (Serial1) {
    Serial1.println(line);
  }
#else
  (void)phase;
  (void)detail;
#endif
}

void voiceHubTaskMain(void* param) {
  auto* hub = static_cast<VoiceHub*>(param);
  if (hub == nullptr) {
    vTaskDelete(nullptr);
    return;
  }
  hub->taskLoop();
}

extern const uint8_t wake_ack_wozai_16k_pcm_start[] asm("_binary_wake_ack_wozai_16k_pcm_start");
extern const uint8_t wake_ack_wozai_16k_pcm_end[] asm("_binary_wake_ack_wozai_16k_pcm_end");
#endif

}  // namespace

struct VoiceHub::Impl {
  bool begun = false;
  bool playbackActive = false;
  bool localWakeAckPending = false;
  bool localWakeAckStarted = false;
  bool localWakeAckDraining = false;
  bool localReplyPending = false;
  bool localReplyStarted = false;
  bool cloudSessionPrepared = false;
  bool speechDetectedInTurn = false;
  bool cloudTurnFinalizePending = false;
  bool frontendVoiceActive = false;
  bool wakeWordHit = false;
  WakeFollowupGate wakeFollowupGate;
  uint32_t lastWakeHandledMs = 0;
  uint32_t listeningStartedMs = 0;
  uint32_t thinkingStartedMs = 0;
  uint32_t debugFeedMicBypassUntilMs = 0;
  uint32_t speechDetectedStartedMs = 0;
  uint32_t lastSpeechActivityMs = 0;
  uint32_t localWakeAckDrainUntilMs = 0;
  size_t localWakeAckOffsetSamples = 0;
  size_t localWakeAckEndSamples = 0;
  size_t localReplyOffsetSamples = 0;
  size_t playbackInterruptedCount = 0;
  size_t wakeWordCount = 0;
  size_t silenceChunksSinceSpeech = 0;
  size_t lastMicBytesRead = 0;
  size_t lastMicFrames24k = 0;
  int16_t lastMicPeak24k = 0;
  int16_t lastMicPeakSlot0 = 0;
  int16_t lastMicPeakSlot1 = 0;
  size_t lastMicSamples16k = 0;
  int16_t lastMicPeak16k = 0;
  int wakeWordIndex = 0;
  float dataVolumeDb = 0.0f;
  int fetchRetValue = 0;
  VoiceMode requestedMode = VoiceMode::SingleTurn;
  VoiceRuntime runtime = makeDefaultVoiceRuntime();
  EspSrFrontend frontend;
  DoubaoSession doubao;
  std::vector<int16_t> mic24k;
  std::vector<int16_t> mic16k;
  std::vector<int16_t> frontendFeedBuffer;
  std::vector<int16_t> pendingCloudMono16;
  std::vector<int16_t> cloudPlaybackSamples;
  std::vector<int16_t> localReplyPcm16;
  int16_t downsampleTriplet[3] = {};
  size_t downsampleTripletCount = 0;

#if APP_VOICE_HUB_HAS_RTOS
  AudioHal audioHal;
  std::vector<uint8_t> rawBus;
  esp_tts_voice_t* localReplyVoice = nullptr;
  esp_tts_handle_t localReplyTts = nullptr;
#endif
};

namespace {

VoiceHub* gVoiceHubInstance = nullptr;

#if APP_VOICE_HUB_HAS_RTOS
SemaphoreHandle_t gVoiceHubMutex = nullptr;
#endif

bool takeVoiceHubLock() {
#if APP_VOICE_HUB_HAS_RTOS
  if (gVoiceHubMutex == nullptr) {
    return true;
  }
  return xSemaphoreTake(gVoiceHubMutex, portMAX_DELAY) == pdTRUE;
#else
  return true;
#endif
}

void giveVoiceHubLock() {
#if APP_VOICE_HUB_HAS_RTOS
  if (gVoiceHubMutex != nullptr) {
    xSemaphoreGive(gVoiceHubMutex);
  }
#endif
}

}  // namespace

VoiceHub::VoiceHub() : impl_(std::make_unique<Impl>()) {}

VoiceHub::~VoiceHub() = default;

bool VoiceHub::playLocalFallbackResponse() {
  impl_->localWakeAckOffsetSamples = 0;
  impl_->localWakeAckEndSamples = 0;
  impl_->localWakeAckStarted = false;
  impl_->localWakeAckDraining = false;
  impl_->localWakeAckDrainUntilMs = 0;
#if APP_VOICE_HUB_HAS_RTOS
  const size_t sampleCount =
      static_cast<size_t>((wake_ack_wozai_16k_pcm_end - wake_ack_wozai_16k_pcm_start) / sizeof(int16_t));
  const auto* samples = reinterpret_cast<const int16_t*>(wake_ack_wozai_16k_pcm_start);
  const WakeAckSpan span = findWakeAckSpan(samples, sampleCount);
  impl_->localWakeAckOffsetSamples = span.startSample;
  impl_->localWakeAckEndSamples = span.endSample;
  impl_->localWakeAckPending = span.valid;
  if (impl_->localWakeAckPending) {
    String detail = "start=";
    detail += String(static_cast<unsigned long>(impl_->localWakeAckOffsetSamples));
    detail += "|end=";
    detail += String(static_cast<unsigned long>(impl_->localWakeAckEndSamples));
    detail += "|samples=";
    detail += String(static_cast<unsigned long>(impl_->localWakeAckEndSamples -
                                               impl_->localWakeAckOffsetSamples));
    emitVoiceDebugEvent("wake_ack_armed", detail);
  }
  return impl_->localWakeAckPending;
#else
  impl_->localWakeAckPending = true;
  impl_->localWakeAckEndSamples = kWakeAckHostSimulatedSamples;
  emitVoiceDebugEvent("wake_ack_armed", "host=1");
  return true;
#endif
}

bool VoiceHub::queueLocalReplyText(const String& text) {
  impl_->localReplyPcm16.clear();
  impl_->localReplyOffsetSamples = 0;
  impl_->localReplyPending = false;
  impl_->localReplyStarted = false;

#if APP_VOICE_HUB_HAS_RTOS
  const String normalized = normalizeLocalReplyText(text);
  if (!shouldUseLocalChatTtsFallback(normalized, 0)) {
    return false;
  }

  if (impl_->localReplyVoice == nullptr) {
    impl_->localReplyVoice = esp_tts_voice_set_init(&esp_tts_voice_xiaole, nullptr);
    if (impl_->localReplyVoice == nullptr) {
      return false;
    }
  }

  if (impl_->localReplyTts == nullptr) {
    impl_->localReplyTts = esp_tts_create(impl_->localReplyVoice);
    if (impl_->localReplyTts == nullptr) {
      return false;
    }
  }

  esp_tts_stream_reset(impl_->localReplyTts);
  if (!esp_tts_parse_chinese(impl_->localReplyTts, normalized.c_str())) {
    esp_tts_stream_reset(impl_->localReplyTts);
    return false;
  }

  while (true) {
    int len = 0;
    short* pcm = esp_tts_stream_play(impl_->localReplyTts, &len, kLocalReplyTtsSpeed);
    if (pcm == nullptr || len <= 0) {
      break;
    }

    const size_t sampleCount = static_cast<size_t>(len) / sizeof(int16_t);
    if (sampleCount == 0) {
      continue;
    }
    impl_->localReplyPcm16.insert(impl_->localReplyPcm16.end(), pcm, pcm + sampleCount);
  }
  esp_tts_stream_reset(impl_->localReplyTts);

  if (impl_->localReplyPcm16.empty()) {
    return false;
  }

  impl_->localReplyPending = true;
  emitVoiceDebugEvent(
      "local_reply_armed",
      String("chars=") + String(static_cast<unsigned long>(normalized.length())) + "|samples=" +
          String(static_cast<unsigned long>(impl_->localReplyPcm16.size())));
  return true;
#else
  (void)text;
  return false;
#endif
}

bool VoiceHub::serviceLocalWakeAckPlayback() {
  if (impl_->localWakeAckDraining) {
#if APP_VOICE_HUB_HAS_RTOS
    if (impl_->rawBus.size() < kWakeAckChunkBytes) {
      impl_->rawBus.assign(kWakeAckChunkBytes, 0);
    } else {
      std::fill(impl_->rawBus.begin(), impl_->rawBus.begin() + static_cast<long long>(kWakeAckChunkBytes), 0);
    }
    (void)impl_->audioHal.writeSpeaker(impl_->rawBus.data(), kWakeAckChunkBytes, 40);
#endif
#if __has_include(<Arduino.h>)
    if (millis() < impl_->localWakeAckDrainUntilMs) {
      return true;
    }
#endif
    finishLocalWakeAckPlayback();
    return true;
  }

  if (!impl_->localWakeAckPending) {
    return true;
  }

#if APP_VOICE_HUB_HAS_RTOS
  if (impl_->rawBus.size() < kWakeAckChunkBytes) {
    impl_->rawBus.assign(kWakeAckChunkBytes, 0);
  }

  const size_t sampleCount =
      static_cast<size_t>((wake_ack_wozai_16k_pcm_end - wake_ack_wozai_16k_pcm_start) / sizeof(int16_t));
  const auto* samples = reinterpret_cast<const int16_t*>(wake_ack_wozai_16k_pcm_start);
  if (sampleCount == 0 || impl_->localWakeAckEndSamples <= impl_->localWakeAckOffsetSamples) {
    impl_->localWakeAckPending = false;
    finishLocalWakeAckPlayback();
    return true;
  }

  const size_t frameCount =
      std::min(kWakeAckFramesPerChunk, impl_->localWakeAckEndSamples - impl_->localWakeAckOffsetSamples);
  if (!impl_->localWakeAckStarted) {
    impl_->localWakeAckStarted = true;
    emitVoiceDebugEvent("wake_ack_start");
  }
  for (size_t i = 0; i < frameCount; ++i) {
    const int16_t amplified =
        applyPcmGain(samples[impl_->localWakeAckOffsetSamples + i], kWakeAckGain);
    writePcm16ToStereoFrame(impl_->rawBus.data() + (i * kVoiceI2sBusFrameBytes), amplified);
  }
  const size_t bytesToWrite = frameCount * kVoiceI2sBusFrameBytes;
  if (bytesToWrite == 0 ||
      impl_->audioHal.writeSpeaker(impl_->rawBus.data(), bytesToWrite, 120) != bytesToWrite) {
    impl_->localWakeAckPending = false;
    finishLocalWakeAckPlayback();
    return true;
  }
  impl_->localWakeAckOffsetSamples += frameCount;
  if (impl_->localWakeAckOffsetSamples < impl_->localWakeAckEndSamples) {
    return true;
  }
#else
  impl_->localWakeAckOffsetSamples += kWakeAckFramesPerChunk;
  if (impl_->localWakeAckOffsetSamples < impl_->localWakeAckEndSamples) {
    return true;
  }
#endif

  impl_->localWakeAckPending = false;
#if __has_include(<Arduino.h>)
  impl_->localWakeAckDraining = true;
  impl_->localWakeAckDrainUntilMs = millis() + kWakeAckDrainMs;
  emitVoiceDebugEvent("wake_ack_drain", String("ms=") + String(kWakeAckDrainMs));
#else
  finishLocalWakeAckPlayback();
#endif
  return true;
}

bool VoiceHub::serviceLocalReplyPlayback() {
  if (!impl_->localReplyPending) {
    return true;
  }

#if APP_VOICE_HUB_HAS_RTOS
  if (impl_->rawBus.size() < kRawBusChunkBytes) {
    impl_->rawBus.assign(kRawBusChunkBytes, 0);
  }

  const size_t remaining = impl_->localReplyPcm16.size() - impl_->localReplyOffsetSamples;
  const size_t sampleCount = std::min(kLocalReplyChunkSamples, remaining);
  if (sampleCount == 0) {
    impl_->localReplyPending = false;
    impl_->localReplyStarted = false;
    impl_->localReplyOffsetSamples = 0;
    impl_->localReplyPcm16.clear();
    handlePlaybackFinished();
    return true;
  }

  if (!impl_->localReplyStarted) {
    impl_->localReplyStarted = true;
    emitVoiceDebugEvent("local_reply_start");
    handlePlaybackStarted();
  }

  const size_t bytesToWrite = encodeMonoSamplesToBusFrames(
      impl_->rawBus.data(),
      impl_->rawBus.size(),
      impl_->localReplyPcm16.data() + impl_->localReplyOffsetSamples,
      sampleCount);
  if (bytesToWrite == 0 ||
      impl_->audioHal.writeSpeaker(impl_->rawBus.data(), bytesToWrite, 120) != bytesToWrite) {
    impl_->localReplyPending = false;
    impl_->localReplyStarted = false;
    impl_->localReplyOffsetSamples = 0;
    impl_->localReplyPcm16.clear();
    applyVoiceEvent(impl_->runtime,
                    VoiceEvent(VoiceEventType::Fault,
                               impl_->runtime.mode,
                               VoiceSource::System,
                               "local_reply_playback_failed"));
    return false;
  }

  impl_->localReplyOffsetSamples += sampleCount;
  if (impl_->localReplyOffsetSamples < impl_->localReplyPcm16.size()) {
    return true;
  }

  impl_->localReplyPending = false;
  impl_->localReplyStarted = false;
  impl_->localReplyOffsetSamples = 0;
  impl_->localReplyPcm16.clear();
  emitVoiceDebugEvent("local_reply_done");
  handlePlaybackFinished();
#endif
  return true;
}

void VoiceHub::finishLocalWakeAckPlayback() {
#if APP_VOICE_HUB_HAS_RTOS
  impl_->audioHal.stopPlayback();
#endif
  const bool wasStarted = impl_->localWakeAckStarted;
  impl_->localWakeAckPending = false;
  impl_->localWakeAckStarted = false;
  impl_->localWakeAckDraining = false;
  impl_->localWakeAckDrainUntilMs = 0;
  impl_->localWakeAckOffsetSamples = 0;
  impl_->localWakeAckEndSamples = 0;
#if __has_include(<Arduino.h>)
  if (wasStarted) {
    emitVoiceDebugEvent("wake_ack_done");
  }
  const uint32_t nowMs = millis();
  impl_->debugFeedMicBypassUntilMs = nowMs + kWakeAckMicBypassMs;
  armWakeFollowupGate(impl_->wakeFollowupGate, nowMs, kWakeAckMicBypassMs);
  emitVoiceDebugEvent("followup_window_open",
                      String("delay_ms=") + String(kWakeAckMicBypassMs) +
                          "|timeout_ms=" + String(kWakeFollowupTimeoutMs));
  impl_->listeningStartedMs = nowMs;
#endif
}

void VoiceHub::resetDebugWindow() {
  impl_->frontendVoiceActive = false;
  impl_->wakeWordHit = false;
  impl_->lastMicBytesRead = 0;
  impl_->lastMicFrames24k = 0;
  impl_->lastMicPeak24k = 0;
  impl_->lastMicPeakSlot0 = 0;
  impl_->lastMicPeakSlot1 = 0;
  impl_->lastMicSamples16k = 0;
  impl_->lastMicPeak16k = 0;
  impl_->wakeWordIndex = 0;
  impl_->dataVolumeDb = 0.0f;
  impl_->fetchRetValue = 0;
}

void VoiceHub::resetTurnTracking() {
  impl_->speechDetectedInTurn = false;
  impl_->silenceChunksSinceSpeech = 0;
  impl_->speechDetectedStartedMs = 0;
  impl_->lastSpeechActivityMs = 0;
  resetWakeFollowupGate(impl_->wakeFollowupGate);
}

void VoiceHub::clearPendingCloudAudio() {
  impl_->pendingCloudMono16.clear();
}

void VoiceHub::closeCloudSession() {
  impl_->doubao.close();
  impl_->cloudSessionPrepared = false;
  impl_->cloudTurnFinalizePending = false;
  clearPendingCloudAudio();
}

void VoiceHub::resetToIdle() {
  if (isListeningState(impl_->runtime.state)) {
    emitVoiceDebugEvent("idle_reset", "from=listening");
  }
  resetTurnTracking();
  closeCloudSession();
  impl_->localReplyPending = false;
  impl_->localReplyStarted = false;
  impl_->localReplyOffsetSamples = 0;
  impl_->localReplyPcm16.clear();
  impl_->localWakeAckPending = false;
  impl_->localWakeAckStarted = false;
  impl_->localWakeAckDraining = false;
  impl_->localWakeAckDrainUntilMs = 0;
  impl_->localWakeAckOffsetSamples = 0;
  impl_->localWakeAckEndSamples = 0;
  impl_->playbackActive = false;
  impl_->thinkingStartedMs = 0;
  impl_->debugFeedMicBypassUntilMs = 0;
  impl_->runtime = makeDefaultVoiceRuntime();
}

bool VoiceHub::prepareCloudSession() {
  if (impl_->cloudSessionPrepared) {
    return true;
  }

  const char* errorStatus = nullptr;
  if (!impl_->doubao.begin()) {
    errorStatus = "cloud_begin_failed";
  } else if (!impl_->doubao.isOpen() && !impl_->doubao.open()) {
    errorStatus = "cloud_open_failed";
  } else if (!impl_->doubao.isSessionStarted() &&
             !impl_->doubao.startSession(voiceInputModeForCloud())) {
    errorStatus = "cloud_start_session_failed";
  } else {
    impl_->cloudSessionPrepared = true;
  }

  if (errorStatus != nullptr) {
    impl_->cloudSessionPrepared = false;
    emitVoiceDebugEvent("cloud_prepare_failed", String("code=") + errorStatus);
    applyVoiceEvent(impl_->runtime,
                    VoiceEvent(VoiceEventType::Fault,
                               impl_->runtime.mode,
                               VoiceSource::System,
                               errorStatus));
    return false;
  }

  return true;
}

bool VoiceHub::flushPendingCloudAudio() {
  if (!impl_->cloudSessionPrepared || !impl_->doubao.isSessionConfirmed() ||
      impl_->pendingCloudMono16.empty()) {
    return true;
  }

  const auto* bytes =
      reinterpret_cast<const uint8_t*>(impl_->pendingCloudMono16.data());
  const size_t byteCount = impl_->pendingCloudMono16.size() * sizeof(int16_t);
  if (!impl_->doubao.sendAudioChunk(bytes, byteCount)) {
    applyVoiceEvent(impl_->runtime,
                    VoiceEvent(VoiceEventType::Fault,
                               impl_->runtime.mode,
                               VoiceSource::System,
                               "cloud_uplink_failed"));
    impl_->cloudSessionPrepared = false;
    return false;
  }

  impl_->pendingCloudMono16.clear();
  return true;
}

bool VoiceHub::serviceCloudSession() {
  impl_->doubao.poll();

  String error;
  if (impl_->doubao.takeFault(&error)) {
    const DoubaoDebugSnapshot debug = impl_->doubao.debugSnapshot();
    if (shouldUseLocalChatTtsFallback(debug.lastChatText, debug.ttsResponseCount) &&
        queueLocalReplyText(debug.lastChatText)) {
      emitVoiceDebugEvent("local_reply_fallback",
                          String("reason=") + error + "|samples=" +
                              String(static_cast<unsigned long>(impl_->localReplyPcm16.size())));
      closeCloudSession();
      impl_->thinkingStartedMs = 0;
      return true;
    }
    applyVoiceEvent(impl_->runtime,
                    VoiceEvent(VoiceEventType::Fault,
                               impl_->runtime.mode,
                               VoiceSource::System,
                               error.c_str()));
    closeCloudSession();
    return false;
  }

  if (!finalizeCloudTurnIfReady()) {
    return false;
  }

#if __has_include(<Arduino.h>)
  if (impl_->runtime.state == VoiceState::Thinking && impl_->thinkingStartedMs != 0 &&
      millis() - impl_->thinkingStartedMs >= kCloudThinkingTimeoutMs) {
    const DoubaoDebugSnapshot debug = impl_->doubao.debugSnapshot();
    if (shouldUseLocalChatTtsFallback(debug.lastChatText, debug.ttsResponseCount) &&
        queueLocalReplyText(debug.lastChatText)) {
      emitVoiceDebugEvent(
          "local_reply_fallback",
          String("reason=cloud_timeout|samples=") +
              String(static_cast<unsigned long>(impl_->localReplyPcm16.size())));
      closeCloudSession();
      impl_->thinkingStartedMs = 0;
      return true;
    }
    String timeoutDetail = "cloud_response_timeout";
    timeoutDetail += "_evt=";
    timeoutDetail += String(debug.lastEventId);
    timeoutDetail += "_sess=";
    timeoutDetail += debug.sessionConfirmed ? "1" : "0";
    timeoutDetail += "_audio=";
    timeoutDetail += String(debug.audioBytesSent);
    timeoutDetail += "_tts=";
    timeoutDetail += String(debug.ttsResponseCount);
    timeoutDetail += "_trace=";
    timeoutDetail += debug.recentEventTrace;
    if (!debug.lastAsrText.isEmpty()) {
      timeoutDetail += "_asr=";
      timeoutDetail += truncateDebugText(debug.lastAsrText);
    }
    if (!debug.lastChatText.isEmpty()) {
      timeoutDetail += "_chat=";
      timeoutDetail += truncateDebugText(debug.lastChatText);
    }
    if (!debug.lastTtsText.isEmpty()) {
      timeoutDetail += "_ttsText=";
      timeoutDetail += truncateDebugText(debug.lastTtsText);
    }
    emitVoiceDebugEvent("cloud_timeout", timeoutDetail);
    applyVoiceEvent(impl_->runtime,
                    VoiceEvent(VoiceEventType::Fault,
                               impl_->runtime.mode,
                               VoiceSource::System,
                               timeoutDetail.c_str()));
    closeCloudSession();
    impl_->thinkingStartedMs = 0;
    return false;
  }
#endif

  if (impl_->doubao.takePlaybackStarted() && !impl_->playbackActive) {
    handlePlaybackStarted();
  }

#if APP_VOICE_HUB_HAS_RTOS
  while (impl_->doubao.consumePlaybackPcm16(impl_->cloudPlaybackSamples, kCloudPlaybackChunkSamples)) {
    if (!impl_->playbackActive) {
      handlePlaybackStarted();
    }

    const size_t bytesToWrite = encodeMonoSamplesToBusFrames(impl_->rawBus.data(),
                                                             impl_->rawBus.size(),
                                                             impl_->cloudPlaybackSamples.data(),
                                                             impl_->cloudPlaybackSamples.size());
    if (bytesToWrite == 0 ||
        impl_->audioHal.writeSpeaker(impl_->rawBus.data(), bytesToWrite, 120) != bytesToWrite) {
      applyVoiceEvent(impl_->runtime,
                      VoiceEvent(VoiceEventType::Fault,
                                 impl_->runtime.mode,
                                 VoiceSource::System,
                                 "cloud_playback_failed"));
      closeCloudSession();
      return false;
    }
  }
#endif

  if (impl_->doubao.takePlaybackFinished()) {
    handlePlaybackFinished();
  }

  return true;
}

bool VoiceHub::finalizeCloudTurnIfReady() {
  if (!impl_->cloudTurnFinalizePending) {
    return true;
  }

  if (!impl_->cloudSessionPrepared || !impl_->doubao.isSessionConfirmed()) {
    return true;
  }

  if (!flushPendingCloudAudio()) {
    return false;
  }

  if (impl_->doubao.audioBytesSent() == 0) {
    impl_->cloudTurnFinalizePending = false;
    resetToIdle();
    return true;
  }

  if (!impl_->doubao.isAsrEnded() && !impl_->doubao.endAsr()) {
    applyVoiceEvent(impl_->runtime,
                    VoiceEvent(VoiceEventType::Fault,
                               impl_->runtime.mode,
                               VoiceSource::System,
                               "cloud_end_asr_failed"));
    impl_->cloudSessionPrepared = false;
    return false;
  }

  impl_->cloudTurnFinalizePending = false;
  impl_->thinkingStartedMs = 0;
  applyVoiceEvent(impl_->runtime,
                  VoiceEvent(VoiceEventType::UserTurnFinished, impl_->runtime.mode));
#if __has_include(<Arduino.h>)
  impl_->thinkingStartedMs = millis();
#endif
  return true;
}

bool VoiceHub::beginListeningTurn() {
  resetTurnTracking();
  clearPendingCloudAudio();
  impl_->cloudTurnFinalizePending = false;
#if __has_include(<Arduino.h>)
  impl_->listeningStartedMs = millis();
#else
  impl_->listeningStartedMs = 0;
#endif
  return true;
}

bool VoiceHub::begin() {
  impl_->runtime = makeDefaultVoiceRuntime();
  impl_->playbackActive = false;
  impl_->localWakeAckPending = false;
  impl_->playbackInterruptedCount = 0;
  impl_->cloudSessionPrepared = false;
  impl_->speechDetectedInTurn = false;
  impl_->wakeWordCount = 0;
  impl_->silenceChunksSinceSpeech = 0;
  impl_->requestedMode = VoiceMode::SingleTurn;
  impl_->mic24k.clear();
  impl_->mic16k.clear();
  impl_->frontendFeedBuffer.clear();
  impl_->pendingCloudMono16.clear();
  impl_->cloudPlaybackSamples.clear();
  impl_->localReplyPcm16.clear();
  impl_->downsampleTripletCount = 0;
  resetDebugWindow();

#if APP_VOICE_HUB_HAS_RTOS
  if (!impl_->audioHal.begin()) {
    return false;
  }
  impl_->rawBus.assign(kRawBusChunkBytes, 0);
#endif

  if (!impl_->frontend.begin()) {
    return false;
  }

  impl_->doubao.begin();
  impl_->begun = true;
  return true;
}

void VoiceHub::requestMode(VoiceMode mode) {
  impl_->requestedMode = mode == VoiceMode::Unknown ? VoiceMode::SingleTurn : mode;
}

bool VoiceHub::startRequestedMode(VoiceSource source) {
  if (!impl_->begun) {
    return false;
  }

  if (impl_->playbackActive) {
    interruptPlayback(source);
  }

  const VoiceSource resolvedSource = source == VoiceSource::None ? VoiceSource::System : source;
  if (impl_->requestedMode == VoiceMode::Chat) {
    applyVoiceEvent(impl_->runtime,
                    VoiceEvent(VoiceEventType::StartChat, VoiceMode::Chat, resolvedSource));
  } else {
    applyVoiceEvent(impl_->runtime,
                    VoiceEvent(VoiceEventType::StartSingleTurn,
                               VoiceMode::SingleTurn,
                               resolvedSource));
  }
  return beginListeningTurn();
}

void VoiceHub::handleWakeWord() {
  if (!impl_->begun) {
    return;
  }

#if __has_include(<Arduino.h>)
  const uint32_t nowMs = millis();
  if (impl_->lastWakeHandledMs != 0 && nowMs - impl_->lastWakeHandledMs < kWakeWordRearmMs) {
    emitVoiceDebugEvent("wake_ignored", "reason=rearm");
    return;
  }
  impl_->lastWakeHandledMs = nowMs;
#endif

  if (impl_->playbackActive) {
    interruptPlayback(VoiceSource::WakeWord);
  } else if (impl_->runtime.sessionActive) {
    stopSession(VoiceSource::WakeWord);
  }

  applyVoiceEvent(impl_->runtime, VoiceEvent(VoiceEventType::WakeWordDetected));
  applyVoiceEvent(impl_->runtime,
                  VoiceEvent(VoiceEventType::StartSingleTurn,
                             VoiceMode::SingleTurn,
                             VoiceSource::WakeWord));
  beginListeningTurn();
  emitVoiceDebugEvent("wake_accepted", String("state=") + voiceStateWireText(impl_->runtime.state));
#if __has_include(<Arduino.h>)
  armWakeFollowupGate(impl_->wakeFollowupGate, millis(), kWakeFollowupIgnoreMs);
#else
  resetWakeFollowupGate(impl_->wakeFollowupGate);
#endif
  if (!playLocalFallbackResponse()) {
    finishLocalWakeAckPlayback();
  }
}

void VoiceHub::handleUserTurnComplete() {
  if (!impl_->begun || !impl_->runtime.sessionActive || impl_->cloudTurnFinalizePending) {
    return;
  }

  impl_->localWakeAckPending = false;
  impl_->localWakeAckOffsetSamples = 0;
  impl_->localWakeAckEndSamples = 0;
  impl_->localWakeAckDraining = false;
  impl_->localWakeAckDrainUntilMs = 0;
#if APP_VOICE_HUB_HAS_RTOS
  impl_->audioHal.stopPlayback();
#endif
  resetTurnTracking();
  impl_->cloudTurnFinalizePending = true;
  emitVoiceDebugEvent("user_turn_complete",
                      String("pcm16=") + String(static_cast<unsigned long>(impl_->pendingCloudMono16.size())));

  if (!prepareCloudSession()) {
    return;
  }

  finalizeCloudTurnIfReady();
}

void VoiceHub::handlePlaybackStarted() {
  if (!impl_->begun || !impl_->runtime.sessionActive) {
    return;
  }

  impl_->playbackActive = true;
  applyVoiceEvent(impl_->runtime, VoiceEvent(VoiceEventType::TtsStarted, impl_->runtime.mode));
}

void VoiceHub::handlePlaybackFinished() {
  if (!impl_->begun) {
    return;
  }

#if APP_VOICE_HUB_HAS_RTOS
  impl_->audioHal.stopPlayback();
#endif
  impl_->playbackActive = false;
  impl_->thinkingStartedMs = 0;
  applyVoiceEvent(impl_->runtime, VoiceEvent(VoiceEventType::TtsFinished, impl_->runtime.mode));
  resetTurnTracking();
  clearPendingCloudAudio();
  if (!isListeningState(impl_->runtime.state)) {
    closeCloudSession();
    return;
  }
  beginListeningTurn();
}

void VoiceHub::interruptPlayback(VoiceSource source) {
  if (!impl_->begun) {
    return;
  }

#if APP_VOICE_HUB_HAS_RTOS
  impl_->audioHal.stopPlayback();
#endif
  impl_->playbackActive = false;
  impl_->localWakeAckPending = false;
  impl_->localWakeAckOffsetSamples = 0;
  impl_->localWakeAckEndSamples = 0;
  impl_->localWakeAckDraining = false;
  impl_->localWakeAckDrainUntilMs = 0;
  impl_->thinkingStartedMs = 0;
  ++impl_->playbackInterruptedCount;
  resetTurnTracking();
  closeCloudSession();
  applyVoiceEvent(impl_->runtime, VoiceEvent(VoiceEventType::Abort, impl_->runtime.mode, source));
}

void VoiceHub::stopSession(VoiceSource) {
  if (!impl_->begun) {
    return;
  }

#if APP_VOICE_HUB_HAS_RTOS
  impl_->audioHal.stopPlayback();
#endif
  impl_->playbackActive = false;
  impl_->localWakeAckPending = false;
  impl_->localWakeAckOffsetSamples = 0;
  impl_->localWakeAckEndSamples = 0;
  impl_->localWakeAckDraining = false;
  impl_->localWakeAckDrainUntilMs = 0;
  impl_->thinkingStartedMs = 0;
  resetTurnTracking();
  closeCloudSession();
  impl_->runtime = makeDefaultVoiceRuntime();
}

bool VoiceHub::ingestMonoPcm16(const int16_t* samples, size_t sampleCount) {
  if (!impl_->begun || samples == nullptr || sampleCount == 0) {
    return false;
  }

  impl_->frontendFeedBuffer.insert(impl_->frontendFeedBuffer.end(), samples, samples + sampleCount);
  const size_t frontendChunk = std::max<size_t>(1, impl_->frontend.requiredSamplesPerFeed());

  while (impl_->frontendFeedBuffer.size() >= frontendChunk) {
    if (isListeningState(impl_->runtime.state) && !impl_->cloudTurnFinalizePending) {
      impl_->pendingCloudMono16.insert(impl_->pendingCloudMono16.end(),
                                       impl_->frontendFeedBuffer.begin(),
                                       impl_->frontendFeedBuffer.begin() +
                                           static_cast<long long>(frontendChunk));
    }

    if (impl_->cloudTurnFinalizePending) {
      impl_->frontendFeedBuffer.erase(
          impl_->frontendFeedBuffer.begin(),
          impl_->frontendFeedBuffer.begin() + static_cast<long long>(frontendChunk));
      continue;
    }

    if (!impl_->frontend.feed(impl_->frontendFeedBuffer.data(), frontendChunk)) {
      applyVoiceEvent(impl_->runtime,
                      VoiceEvent(VoiceEventType::Fault,
                                 impl_->runtime.mode,
                                 VoiceSource::System,
                                 "frontend_feed_failed"));
      impl_->frontendFeedBuffer.clear();
      return false;
    }
    impl_->frontendFeedBuffer.erase(
        impl_->frontendFeedBuffer.begin(),
        impl_->frontendFeedBuffer.begin() + static_cast<long long>(frontendChunk));

    impl_->wakeWordHit = impl_->wakeWordHit || impl_->frontend.wakeWordHit();
    impl_->frontendVoiceActive = impl_->frontendVoiceActive || impl_->frontend.voiceActive();
    if (impl_->frontend.wakeWordIndex() > 0) {
      impl_->wakeWordIndex = impl_->frontend.wakeWordIndex();
    }
    impl_->dataVolumeDb = std::max(impl_->dataVolumeDb, impl_->frontend.dataVolumeDb());
    impl_->fetchRetValue = impl_->frontend.fetchRetValue();
    if (impl_->frontend.wakeWordHit()) {
      ++impl_->wakeWordCount;
      if (canAcceptWakeWord(impl_->runtime.state)) {
        handleWakeWord();
        continue;
      }
      if (!isListeningState(impl_->runtime.state)) {
        emitVoiceDebugEvent("wake_ignored", String("reason=state_") + voiceStateWireText(impl_->runtime.state));
        continue;
      }
    }

    if (!isListeningState(impl_->runtime.state)) {
      resetTurnTracking();
      continue;
    }

#if __has_include(<Arduino.h>)
    observeWakeFollowupGate(impl_->wakeFollowupGate, millis());
#else
    resetWakeFollowupGate(impl_->wakeFollowupGate);
#endif

    if (canTreatVoiceAsFollowup(impl_->wakeFollowupGate, impl_->frontend.voiceActive())) {
      if (!impl_->speechDetectedInTurn) {
        emitVoiceDebugEvent("followup_voice_detected",
                            String("peak16=") + String(impl_->lastMicPeak16k));
#if __has_include(<Arduino.h>)
        impl_->speechDetectedStartedMs = millis();
        impl_->lastSpeechActivityMs = impl_->speechDetectedStartedMs;
#endif
      }
      impl_->speechDetectedInTurn = true;
      impl_->silenceChunksSinceSpeech = 0;
#if __has_include(<Arduino.h>)
      impl_->lastSpeechActivityMs = millis();
#endif
      continue;
    }

    if (!impl_->speechDetectedInTurn) {
#if __has_include(<Arduino.h>)
      if (impl_->runtime.source == VoiceSource::WakeWord && impl_->listeningStartedMs != 0 &&
          millis() - impl_->listeningStartedMs >= kWakeFollowupTimeoutMs) {
        emitVoiceDebugEvent("followup_timeout");
        resetToIdle();
      }
#endif
      continue;
    }

#if __has_include(<Arduino.h>)
    if (impl_->lastSpeechActivityMs != 0 &&
        millis() - impl_->lastSpeechActivityMs >= kFollowupSilenceCompleteMs) {
      emitVoiceDebugEvent("followup_silence_complete",
                          String("elapsed_ms=") + String(millis() - impl_->lastSpeechActivityMs));
      handleUserTurnComplete();
      continue;
    }
    if (impl_->speechDetectedStartedMs != 0 &&
        millis() - impl_->speechDetectedStartedMs >= kWakeFollowupMaxSpeechMs) {
      emitVoiceDebugEvent("followup_forced_complete",
                          String("elapsed_ms=") + String(millis() - impl_->speechDetectedStartedMs) +
                              "|pcm16=" +
                              String(static_cast<unsigned long>(impl_->pendingCloudMono16.size())));
      handleUserTurnComplete();
    }
#endif
  }

  return true;
}

bool VoiceHub::feedDebugMonoPcm16(const int16_t* samples, size_t sampleCount, bool resetSession) {
  if (!impl_->begun || samples == nullptr || sampleCount == 0) {
    return false;
  }

  if (resetSession) {
    stopSession(VoiceSource::System);
    impl_->frontendFeedBuffer.clear();
    impl_->pendingCloudMono16.clear();
    impl_->cloudPlaybackSamples.clear();
    impl_->mic24k.clear();
    impl_->mic16k.clear();
    impl_->downsampleTripletCount = 0;
    resetDebugWindow();
  }

#if __has_include(<Arduino.h>)
  impl_->debugFeedMicBypassUntilMs = millis() + kDebugFeedMicBypassMs;
#endif

  impl_->lastMicBytesRead = std::max(impl_->lastMicBytesRead, sampleCount * sizeof(int16_t));
  impl_->lastMicFrames24k = std::max(impl_->lastMicFrames24k, sampleCount);
  const int16_t peak = peakAbsPcm16(samples, sampleCount);
  impl_->lastMicPeak24k = std::max(impl_->lastMicPeak24k, peak);
  impl_->lastMicPeakSlot0 = std::max(impl_->lastMicPeakSlot0, peak);
  impl_->lastMicSamples16k = std::max(impl_->lastMicSamples16k, sampleCount);
  impl_->lastMicPeak16k = std::max(impl_->lastMicPeak16k, peak);

  return ingestMonoPcm16(samples, sampleCount);
}

bool VoiceHub::debugTextQuery(const char* text) {
  if (!impl_->begun || text == nullptr || text[0] == '\0') {
    return false;
  }

  stopSession(VoiceSource::Uart);
  impl_->requestedMode = VoiceMode::SingleTurn;
  resetTurnTracking();
  clearPendingCloudAudio();

  applyVoiceEvent(impl_->runtime,
                  VoiceEvent(VoiceEventType::StartSingleTurn,
                             VoiceMode::SingleTurn,
                             VoiceSource::Uart));
  if (!impl_->doubao.sendTextQuery(String(text))) {
    String error;
    if (impl_->doubao.takeFault(&error)) {
      applyVoiceEvent(impl_->runtime,
                      VoiceEvent(VoiceEventType::Fault,
                                 impl_->runtime.mode,
                                 VoiceSource::System,
                                 error.c_str()));
      closeCloudSession();
    }
    return false;
  }

  impl_->cloudSessionPrepared = true;
  impl_->speechDetectedInTurn = true;
  impl_->cloudTurnFinalizePending = false;
  applyVoiceEvent(impl_->runtime, VoiceEvent(VoiceEventType::UserTurnFinished, VoiceMode::SingleTurn));
#if __has_include(<Arduino.h>)
  impl_->thinkingStartedMs = millis();
#endif
  return true;
}

bool VoiceHub::serviceOnce() {
  if (!impl_->begun) {
    return false;
  }

  if (!serviceCloudSession()) {
    return false;
  }

  if (!serviceLocalWakeAckPlayback()) {
    return false;
  }

  if (!serviceLocalReplyPlayback()) {
    return false;
  }

#if APP_VOICE_HUB_HAS_RTOS
  if (impl_->rawBus.size() != kRawBusChunkBytes) {
    impl_->rawBus.assign(kRawBusChunkBytes, 0);
  }
  bool shouldReadHardwareMic = true;
  if (impl_->localWakeAckPending || impl_->localWakeAckDraining || impl_->localReplyPending ||
      impl_->playbackActive) {
    shouldReadHardwareMic = false;
  }
#if __has_include(<Arduino.h>)
  if (shouldReadHardwareMic && impl_->debugFeedMicBypassUntilMs != 0) {
    const uint32_t nowMs = millis();
    if (nowMs < impl_->debugFeedMicBypassUntilMs) {
      shouldReadHardwareMic = false;
    } else {
      impl_->debugFeedMicBypassUntilMs = 0;
    }
  }
#endif

  const size_t bytesRead = shouldReadHardwareMic
                               ? impl_->audioHal.readMic(impl_->rawBus.data(),
                                                         impl_->rawBus.size(),
                                                         kVoiceHubLoopDelayMs)
                               : 0;
  impl_->lastMicBytesRead = std::max(impl_->lastMicBytesRead, bytesRead);
  if (bytesRead > 0) {
    impl_->mic24k.clear();
    impl_->mic24k.reserve(bytesRead / kVoiceI2sBusFrameBytes);
    int32_t slot0Peak = 0;
    int32_t slot1Peak = 0;
    for (size_t offset = 0; offset + kVoiceI2sBusFrameBytes <= bytesRead;
         offset += kVoiceI2sBusFrameBytes) {
      const int16_t slot0Sample = collapseBusSlotToPcm16(impl_->rawBus.data() + offset, 0);
      const int16_t slot1Sample = collapseBusSlotToPcm16(impl_->rawBus.data() + offset, 1);
      slot0Peak = std::max(slot0Peak, std::abs(static_cast<int32_t>(slot0Sample)));
      slot1Peak = std::max(slot1Peak, std::abs(static_cast<int32_t>(slot1Sample)));
      impl_->mic24k.push_back(
          collapseBusSlotToPcm16(impl_->rawBus.data() + offset, kVoiceMicBusSlotIndex));
    }
    impl_->lastMicFrames24k = std::max(impl_->lastMicFrames24k, impl_->mic24k.size());
    impl_->lastMicPeak24k =
        std::max(impl_->lastMicPeak24k, peakAbsPcm16(impl_->mic24k.data(), impl_->mic24k.size()));
    impl_->lastMicPeakSlot0 = static_cast<int16_t>(
        std::max<int32_t>(impl_->lastMicPeakSlot0, std::min<int32_t>(slot0Peak, 32767)));
    impl_->lastMicPeakSlot1 = static_cast<int16_t>(
        std::max<int32_t>(impl_->lastMicPeakSlot1, std::min<int32_t>(slot1Peak, 32767)));

    impl_->mic16k.clear();
    if constexpr (kVoiceI2sBusSampleRate == kVoiceInputSampleRate) {
      impl_->mic16k = impl_->mic24k;
      impl_->downsampleTripletCount = 0;
    } else {
      impl_->mic16k.reserve((impl_->mic24k.size() / 3) * 2 + 2);
      for (int16_t sample : impl_->mic24k) {
        impl_->downsampleTriplet[impl_->downsampleTripletCount++] = sample;
        if (impl_->downsampleTripletCount == 3) {
          impl_->mic16k.push_back(impl_->downsampleTriplet[0]);
          impl_->mic16k.push_back(
              static_cast<int16_t>((static_cast<int32_t>(impl_->downsampleTriplet[1]) +
                                    static_cast<int32_t>(impl_->downsampleTriplet[2])) /
                                   2));
          impl_->downsampleTripletCount = 0;
        }
      }
    }
    impl_->lastMicSamples16k = std::max(impl_->lastMicSamples16k, impl_->mic16k.size());
    if (!impl_->mic16k.empty()) {
      impl_->lastMicPeak16k =
          std::max(impl_->lastMicPeak16k, peakAbsPcm16(impl_->mic16k.data(), impl_->mic16k.size()));
    }

    if (!impl_->mic16k.empty() &&
        !ingestMonoPcm16(impl_->mic16k.data(), impl_->mic16k.size())) {
      impl_->mic16k.clear();
      return false;
    }
  }
#endif

  return serviceCloudSession();
}

void VoiceHub::taskLoop() {
  while (true) {
    if (takeVoiceHubLock()) {
      serviceOnce();
      giveVoiceHubLock();
    }
#if APP_VOICE_HUB_HAS_RTOS
    vTaskDelay(pdMS_TO_TICKS(kVoiceHubLoopDelayMs));
#else
    break;
#endif
  }
}

const VoiceRuntime& VoiceHub::runtime() const {
  return impl_->runtime;
}

size_t VoiceHub::playbackInterruptedCount() const {
  return impl_->playbackInterruptedCount;
}

size_t VoiceHub::pendingCloudAudioBytes() const {
  return impl_->pendingCloudMono16.size() * sizeof(int16_t);
}

bool VoiceHub::cloudSessionPrepared() const {
  return impl_->cloudSessionPrepared;
}

VoiceDebugSnapshot VoiceHub::debugSnapshot() const {
  VoiceDebugSnapshot snapshot;
  snapshot.available = impl_->begun;
  snapshot.playbackActive = impl_->playbackActive;
  snapshot.cloudSessionPrepared = impl_->cloudSessionPrepared;
  snapshot.speechDetectedInTurn = impl_->speechDetectedInTurn;
  snapshot.frontendVoiceActive = impl_->frontendVoiceActive;
  snapshot.wakeWordHit = impl_->wakeWordHit;
  snapshot.wakeWordCount = impl_->wakeWordCount;
  snapshot.selectedSlot = kVoiceMicBusSlotIndex;
  snapshot.lastMicBytesRead = impl_->lastMicBytesRead;
  snapshot.lastReadError = impl_->audioHal.lastReadError();
  snapshot.lastReadTimedOut = impl_->audioHal.lastReadTimedOut();
  snapshot.readTimeoutCount = impl_->audioHal.readTimeoutCount();
  snapshot.lastMicFrames24k = impl_->lastMicFrames24k;
  snapshot.lastMicPeak24k = impl_->lastMicPeak24k;
  snapshot.lastMicPeakSlot0 = impl_->lastMicPeakSlot0;
  snapshot.lastMicPeakSlot1 = impl_->lastMicPeakSlot1;
  snapshot.lastMicSamples16k = impl_->lastMicSamples16k;
  snapshot.lastMicPeak16k = impl_->lastMicPeak16k;
  snapshot.wakeWordIndex = impl_->wakeWordIndex;
  snapshot.dataVolumeDb = impl_->dataVolumeDb;
  snapshot.fetchRetValue = impl_->fetchRetValue;
  const_cast<VoiceHub*>(this)->resetDebugWindow();
  return snapshot;
}

DoubaoDebugSnapshot VoiceHub::cloudDebugSnapshot() const {
  return impl_->doubao.debugSnapshot();
}

bool VoiceHub::playDebugBeep() {
#if APP_VOICE_HUB_HAS_RTOS
  if (!impl_->begun) {
    return false;
  }

  constexpr size_t kChunkFrames = 120;
  const size_t totalFrames =
      (static_cast<size_t>(kVoiceI2sBusSampleRate) * kDebugBeepDurationMs) / 1000U;
  std::vector<uint8_t> chunk(kChunkFrames * kVoiceI2sBusFrameBytes, 0);

  impl_->audioHal.stopPlayback();
  for (size_t frameBase = 0; frameBase < totalFrames; frameBase += kChunkFrames) {
    const size_t frameCount = std::min(kChunkFrames, totalFrames - frameBase);
    for (size_t i = 0; i < frameCount; ++i) {
      const size_t sampleIndex = frameBase + i;
      const float phase =
          (2.0f * kPi * kDebugBeepFrequencyHz * static_cast<float>(sampleIndex)) /
          static_cast<float>(kVoiceI2sBusSampleRate);
      const float envelope = 0.35f;
      const int16_t sample = static_cast<int16_t>(std::sin(phase) * envelope * 32767.0f);
      writePcm16ToStereoFrame(chunk.data() + (i * kVoiceI2sBusFrameBytes), sample);
    }

    const size_t bytesToWrite = frameCount * kVoiceI2sBusFrameBytes;
    if (impl_->audioHal.writeSpeaker(chunk.data(), bytesToWrite, 120) != bytesToWrite) {
      impl_->audioHal.stopPlayback();
      return false;
    }
  }

  impl_->audioHal.stopPlayback();
  return true;
#else
  return false;
#endif
}

void startVoiceHub() {
  static VoiceHub hub;

  gVoiceHubInstance = &hub;

#if APP_VOICE_HUB_HAS_RTOS
  static TaskHandle_t voiceHubTask = nullptr;
  if (voiceHubTask != nullptr) {
    return;
  }

  if (gVoiceHubMutex == nullptr) {
    gVoiceHubMutex = xSemaphoreCreateMutex();
  }

  if (!hub.begin()) {
    reportVoiceHubBeginFailure();
    return;
  }

  if (xTaskCreatePinnedToCore(voiceHubTaskMain,
                              "VoiceHub",
                              kVoiceHubTaskStackWords,
                              &hub,
                              static_cast<UBaseType_t>(kVoiceHubTaskPriority),
                              &voiceHubTask,
                              static_cast<BaseType_t>(kVoiceHubCoreId)) != pdPASS) {
    reportVoiceHubTaskCreateFailure();
  }
#else
  static bool hostStarted = false;
  if (hostStarted) {
    return;
  }
  if (!hub.begin()) {
    return;
  }
  hostStarted = true;
  hub.serviceOnce();
#endif
}

bool requestVoiceStart(VoiceMode mode, VoiceSource source) {
  if (gVoiceHubInstance == nullptr) {
    return false;
  }
  if (!takeVoiceHubLock()) {
    return false;
  }

  gVoiceHubInstance->requestMode(mode);
  const bool ok = gVoiceHubInstance->startRequestedMode(source);
  giveVoiceHubLock();
  return ok;
}

bool requestVoiceStop(VoiceSource source) {
  if (gVoiceHubInstance == nullptr) {
    return false;
  }
  if (!takeVoiceHubLock()) {
    return false;
  }

  const VoiceRuntime runtime = gVoiceHubInstance->runtime();
  if (runtime.state == VoiceState::Idle) {
    giveVoiceHubLock();
    return false;
  }

  gVoiceHubInstance->stopSession(source);
  giveVoiceHubLock();
  return true;
}

bool requestVoiceAbort(VoiceSource source) {
  if (gVoiceHubInstance == nullptr) {
    return false;
  }
  if (!takeVoiceHubLock()) {
    return false;
  }

  const VoiceRuntime runtime = gVoiceHubInstance->runtime();
  if (runtime.state == VoiceState::Idle) {
    giveVoiceHubLock();
    return false;
  }

  gVoiceHubInstance->interruptPlayback(source);
  giveVoiceHubLock();
  return true;
}

VoiceRuntime currentVoiceRuntime() {
  if (gVoiceHubInstance == nullptr) {
    return makeDefaultVoiceRuntime();
  }
  if (!takeVoiceHubLock()) {
    return makeDefaultVoiceRuntime();
  }

  const VoiceRuntime snapshot = gVoiceHubInstance->runtime();
  giveVoiceHubLock();
  return snapshot;
}

bool requestVoiceDebugBeep() {
  if (gVoiceHubInstance == nullptr) {
    return false;
  }
  if (!takeVoiceHubLock()) {
    return false;
  }

  const bool ok = gVoiceHubInstance->playDebugBeep();
  giveVoiceHubLock();
  return ok;
}

bool requestVoiceDebugFeedPcm16(const int16_t* samples, size_t sampleCount, bool resetSession) {
  if (gVoiceHubInstance == nullptr) {
    return false;
  }
  if (!takeVoiceHubLock()) {
    return false;
  }

  const bool ok = gVoiceHubInstance->feedDebugMonoPcm16(samples, sampleCount, resetSession);
  giveVoiceHubLock();
  return ok;
}

bool requestVoiceDebugTextQuery(const char* text) {
  if (gVoiceHubInstance == nullptr || text == nullptr || text[0] == '\0') {
    return false;
  }
  if (!takeVoiceHubLock()) {
    return false;
  }

  const bool ok = gVoiceHubInstance->debugTextQuery(text);
  giveVoiceHubLock();
  return ok;
}

VoiceDebugSnapshot currentVoiceDebugSnapshot() {
  if (gVoiceHubInstance == nullptr) {
    return VoiceDebugSnapshot{};
  }
  if (!takeVoiceHubLock()) {
    return VoiceDebugSnapshot{};
  }

  const VoiceDebugSnapshot snapshot = gVoiceHubInstance->debugSnapshot();
  giveVoiceHubLock();
  return snapshot;
}

DoubaoDebugSnapshot currentVoiceCloudDebugSnapshot() {
  if (gVoiceHubInstance == nullptr) {
    return DoubaoDebugSnapshot{};
  }
  if (!takeVoiceHubLock()) {
    return DoubaoDebugSnapshot{};
  }

  const DoubaoDebugSnapshot snapshot = gVoiceHubInstance->cloudDebugSnapshot();
  giveVoiceHubLock();
  return snapshot;
}

}  // namespace app
