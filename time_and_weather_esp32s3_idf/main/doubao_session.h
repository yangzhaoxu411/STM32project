#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#if __has_include(<Arduino.h>)
#include <Arduino.h>
#else
#include <string>
using String = std::string;
#endif

namespace app {

String buildStartSessionJson();
String buildStartSessionJson(const char* inputMode);
String buildChatTextQueryJson(const char* text);

struct DoubaoDebugSnapshot {
  bool open = false;
  bool sessionStarted = false;
  bool asrEnded = false;
  bool connectionConfirmed = false;
  bool sessionConfirmed = false;
  bool playbackStartedPending = false;
  bool playbackFinishedPending = false;
  size_t audioBytesSent = 0;
  size_t pendingPlaybackSamples = 0;
  size_t playbackReadOffset = 0;
  size_t totalTtsPayloadBytes = 0;
  size_t totalPlaybackSamplesProduced = 0;
  size_t ttsResponseCount = 0;
  uint32_t lastEventId = 0;
  String lastError;
  String lastTerminalError;
  String lastAsrText;
  String lastTtsText;
  String lastChatText;
  String recentEventTrace;
};

class DoubaoSession {
 public:
  DoubaoSession();
  ~DoubaoSession();

  bool begin();
  bool open();
  bool startSession();
  bool startSession(const char* inputMode);
  bool sendTextQuery(const String& text);
  bool sendAudioChunk(const uint8_t* data, size_t len);
  bool endAsr();
  void poll();
  void close();
  void markConnectionConfirmed();
  void markSessionConfirmed();
  bool takePlaybackStarted();
  bool takePlaybackFinished();
  bool takeFault(String* error = nullptr);
  bool consumePlaybackPcm16(std::vector<int16_t>& out, size_t maxSamples);
  DoubaoDebugSnapshot debugSnapshot() const;

  const String& endpoint() const;
  const String& resourceId() const;
  const String& apiKey() const;
  const String& appId() const;
  const String& accessKey() const;
  const String& sessionPayload() const;
  size_t audioBytesSent() const;
  size_t pendingPlaybackSamples() const;
  bool isBegun() const;
  bool isOpen() const;
  bool isSessionStarted() const;
  bool isAsrEnded() const;
  bool isConnectionConfirmed() const;
  bool isSessionConfirmed() const;

  struct Impl;

 private:
  std::unique_ptr<Impl> impl_;
};

}  // namespace app
