#pragma once

#include "voice_types.h"

#include <cstddef>
#include <memory>

namespace app {

struct DoubaoDebugSnapshot;

struct VoiceDebugSnapshot {
  bool available = false;
  bool playbackActive = false;
  bool cloudSessionPrepared = false;
  bool speechDetectedInTurn = false;
  bool frontendVoiceActive = false;
  bool wakeWordHit = false;
  size_t wakeWordCount = 0;
  size_t selectedSlot = 0;
  size_t lastMicBytesRead = 0;
  int32_t lastReadError = 0;
  bool lastReadTimedOut = false;
  uint32_t readTimeoutCount = 0;
  size_t lastMicFrames24k = 0;
  int16_t lastMicPeak24k = 0;
  int16_t lastMicPeakSlot0 = 0;
  int16_t lastMicPeakSlot1 = 0;
  size_t lastMicSamples16k = 0;
  int16_t lastMicPeak16k = 0;
  int wakeWordIndex = 0;
  float dataVolumeDb = 0.0f;
  int fetchRetValue = 0;
};

class VoiceHub {
 public:
  VoiceHub();
  ~VoiceHub();

  VoiceHub(const VoiceHub&) = delete;
  VoiceHub& operator=(const VoiceHub&) = delete;

  bool begin();
  void requestMode(VoiceMode mode);
  bool startRequestedMode(VoiceSource source);
  void handleWakeWord();
  void handleUserTurnComplete();
  void handlePlaybackStarted();
  void handlePlaybackFinished();
  void interruptPlayback(VoiceSource source);
  void stopSession(VoiceSource source);
  bool ingestMonoPcm16(const int16_t* samples, size_t sampleCount);
  bool serviceOnce();
  void taskLoop();

  const VoiceRuntime& runtime() const;
  size_t playbackInterruptedCount() const;
  size_t pendingCloudAudioBytes() const;
  bool cloudSessionPrepared() const;
  VoiceDebugSnapshot debugSnapshot() const;
  DoubaoDebugSnapshot cloudDebugSnapshot() const;
  bool playDebugBeep();
  bool feedDebugMonoPcm16(const int16_t* samples, size_t sampleCount, bool resetSession);
  bool debugTextQuery(const char* text);

 private:
  struct Impl;
  bool playLocalFallbackResponse();
  bool serviceLocalWakeAckPlayback();
  bool queueLocalReplyText(const String& text);
  bool serviceLocalReplyPlayback();
  void finishLocalWakeAckPlayback();
  void resetTurnTracking();
  void clearPendingCloudAudio();
  void closeCloudSession();
  void resetToIdle();
  bool prepareCloudSession();
  bool flushPendingCloudAudio();
  bool finalizeCloudTurnIfReady();
  bool beginListeningTurn();
  bool serviceCloudSession();
  void resetDebugWindow();
  std::unique_ptr<Impl> impl_;
};

void startVoiceHub();
bool requestVoiceStart(VoiceMode mode, VoiceSource source);
bool requestVoiceStop(VoiceSource source);
bool requestVoiceAbort(VoiceSource source);
VoiceRuntime currentVoiceRuntime();
bool requestVoiceDebugBeep();
bool requestVoiceDebugFeedPcm16(const int16_t* samples, size_t sampleCount, bool resetSession);
bool requestVoiceDebugTextQuery(const char* text);
VoiceDebugSnapshot currentVoiceDebugSnapshot();
DoubaoDebugSnapshot currentVoiceCloudDebugSnapshot();

}  // namespace app
