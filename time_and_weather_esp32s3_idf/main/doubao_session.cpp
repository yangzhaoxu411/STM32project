#include "doubao_session.h"

#include "doubao_chat_text_policy.h"

#include "app_config.h"
#include "doubao_socket_close_policy.h"
#include "doubao_socket_wait_policy.h"
#include "doubao_timeout_policy.h"
#include "voice_config.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <memory>
#include <utility>
#include <vector>

#if __has_include(<Arduino.h>) && __has_include(<WiFi.h>) && __has_include(<WiFiClientSecure.h>)
#define APP_HAS_DOUBAO_SOCKET 1
#include <Arduino.h>
#if defined(ESP_PLATFORM)
#include "esp_heap_caps.h"
#endif
#include <WiFi.h>
#include <WiFiClientSecure.h>
#else
#define APP_HAS_DOUBAO_SOCKET 0
#endif

namespace {

constexpr uint8_t kMsgTypeFullClient = 0x1;
constexpr uint8_t kMsgTypeAudioOnlyRequest = 0x2;
constexpr uint8_t kMsgTypeError = 0xF;
constexpr uint8_t kFlagEvent = 0x4;
constexpr uint8_t kSerializationRaw = 0x0;
constexpr uint8_t kSerializationJson = 0x1;
constexpr uint8_t kCompressionNone = 0x0;

constexpr uint32_t kEventStartConnection = 1;
constexpr uint32_t kEventFinishConnection = 2;
constexpr uint32_t kEventStartSession = 100;
constexpr uint32_t kEventFinishSession = 102;
constexpr uint32_t kEventTaskRequest = 200;
constexpr uint32_t kEventChatTextQuery = 501;
constexpr uint32_t kEventEndAsr = 400;
constexpr uint32_t kEventConnectionStarted = 50;
constexpr uint32_t kEventConnectionFailed = 51;
constexpr uint32_t kEventConnectionFinished = 52;
constexpr uint32_t kEventSessionStarted = 150;
constexpr uint32_t kEventSessionFinished = 152;
constexpr uint32_t kEventSessionFailed = 153;
constexpr uint32_t kEventAsrInfo = 450;
constexpr uint32_t kEventAsrResponse = 451;
constexpr uint32_t kEventAsrEnded = 459;
constexpr uint32_t kEventTtsSentenceStart = 350;
constexpr uint32_t kEventTtsResponse = 352;
constexpr uint32_t kEventTtsEnded = 359;
constexpr uint32_t kEventChatResponse = 550;
constexpr uint32_t kEventChatTextQueryConfirmed = 553;
constexpr uint32_t kEventChatEnded = 559;
constexpr uint32_t kEventDialogCommonError = 599;

constexpr uint32_t kSocketReadTimeoutMs = 200;
constexpr uint32_t kSocketConnectTimeoutMs = 12000;
constexpr uint32_t kSessionStartTimeoutMs = 12000;
constexpr uint32_t kSocketTailGraceMs = 10000;
constexpr char kRealtimeUserAgent[] = "esp32s3-realtime/1.0";
constexpr size_t kDebugEventTraceMaxLen = 160;

String escapeJson(const char* input) {
  String out;
  if (input == nullptr) {
    return out;
  }

  for (const unsigned char* p = reinterpret_cast<const unsigned char*>(input); *p != '\0'; ++p) {
    switch (*p) {
      case '\\':
        out += "\\\\";
        break;
      case '"':
        out += "\\\"";
        break;
      case '\b':
        out += "\\b";
        break;
      case '\f':
        out += "\\f";
        break;
      case '\n':
        out += "\\n";
        break;
      case '\r':
        out += "\\r";
        break;
      case '\t':
        out += "\\t";
        break;
      default:
        if (*p < 0x20) {
          char buf[7];
          std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned int>(*p));
          out += buf;
        } else {
          out += static_cast<char>(*p);
        }
        break;
    }
  }

  return out;
}

String toStringUnsigned(unsigned long value) {
#if __has_include(<Arduino.h>)
  return String(value);
#else
  return std::to_string(value);
#endif
}

void appendJsonStringField(String& json, const char* key, const char* value) {
  json += "\"";
  json += key;
  json += "\":\"";
  json += escapeJson(value);
  json += "\"";
}

void appendBe32(uint8_t* buffer, size_t& pos, uint32_t value) {
  buffer[pos++] = static_cast<uint8_t>((value >> 24) & 0xFF);
  buffer[pos++] = static_cast<uint8_t>((value >> 16) & 0xFF);
  buffer[pos++] = static_cast<uint8_t>((value >> 8) & 0xFF);
  buffer[pos++] = static_cast<uint8_t>(value & 0xFF);
}

uint32_t readBe32(const uint8_t* buffer) {
  return (static_cast<uint32_t>(buffer[0]) << 24) |
         (static_cast<uint32_t>(buffer[1]) << 16) |
         (static_cast<uint32_t>(buffer[2]) << 8) | static_cast<uint32_t>(buffer[3]);
}

uint16_t readBe16(const uint8_t* buffer) {
  return (static_cast<uint16_t>(buffer[0]) << 8) | static_cast<uint16_t>(buffer[1]);
}

String base64Encode(const uint8_t* data, size_t len) {
  static const char* kBase64 =
      "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  String out;
  out.reserve(((len + 2) / 3) * 4);

  for (size_t i = 0; i < len; i += 3) {
    uint32_t value = static_cast<uint32_t>(data[i]) << 16;
    if (i + 1 < len) {
      value |= static_cast<uint32_t>(data[i + 1]) << 8;
    }
    if (i + 2 < len) {
      value |= static_cast<uint32_t>(data[i + 2]);
    }

    out += kBase64[(value >> 18) & 0x3F];
    out += kBase64[(value >> 12) & 0x3F];
    out += (i + 1 < len) ? kBase64[(value >> 6) & 0x3F] : '=';
    out += (i + 2 < len) ? kBase64[value & 0x3F] : '=';
  }

  return out;
}

String makeUuidLikeId() {
  static const char* kHex = "0123456789abcdef";
  char out[37];
  for (size_t i = 0; i < sizeof(out) - 1; ++i) {
    if (i == 8 || i == 13 || i == 18 || i == 23) {
      out[i] = '-';
    } else {
#if APP_HAS_DOUBAO_SOCKET
      out[i] = kHex[random(0, 16)];
#else
      out[i] = '0';
#endif
    }
  }
  out[36] = '\0';
  return String(out);
}

String makeWebSocketKey() {
  uint8_t randomBytes[16];
  for (size_t i = 0; i < sizeof(randomBytes); ++i) {
#if APP_HAS_DOUBAO_SOCKET
    randomBytes[i] = static_cast<uint8_t>(random(0, 256));
#else
    randomBytes[i] = static_cast<uint8_t>(i);
#endif
  }
  return base64Encode(randomBytes, sizeof(randomBytes));
}

bool parseWebSocketEndpoint(const String& endpoint, String& host, uint16_t& port, String& path) {
  host = "";
  path = "/";
  port = 0;

  String working = endpoint;
  if (working.startsWith("wss://")) {
    working.remove(0, 6);
    port = 443;
  } else if (working.startsWith("ws://")) {
    working.remove(0, 5);
    port = 80;
  } else {
    return false;
  }

  const int slash = working.indexOf('/');
  String hostPort = slash >= 0 ? working.substring(0, slash) : working;
  if (slash >= 0) {
    path = working.substring(slash);
  }
  if (path.isEmpty()) {
    path = "/";
  }

  const int colon = hostPort.lastIndexOf(':');
  if (colon > 0) {
    host = hostPort.substring(0, colon);
    const long parsedPort = hostPort.substring(colon + 1).toInt();
    if (parsedPort <= 0 || parsedPort > 65535) {
      return false;
    }
    port = static_cast<uint16_t>(parsedPort);
  } else {
    host = hostPort;
  }

  return !host.isEmpty() && port != 0;
}

String extractJsonStringValue(const String& json, const char* key) {
  if (key == nullptr || key[0] == '\0') {
    return "";
  }

  String pattern = "\"";
  pattern += key;
  pattern += "\":";
  const int keyPos = json.indexOf(pattern);
  if (keyPos < 0) {
    return "";
  }

  int valuePos = keyPos + pattern.length();
  while (valuePos < static_cast<int>(json.length()) &&
         (json[valuePos] == ' ' || json[valuePos] == '\t' || json[valuePos] == '\n' ||
          json[valuePos] == '\r')) {
    ++valuePos;
  }
  if (valuePos >= static_cast<int>(json.length()) || json[valuePos] != '"') {
    return "";
  }

  ++valuePos;
  String value;
  bool escaping = false;
  for (int i = valuePos; i < static_cast<int>(json.length()); ++i) {
    const char ch = json[i];
    if (escaping) {
      value += ch;
      escaping = false;
      continue;
    }
    if (ch == '\\') {
      escaping = true;
      continue;
    }
    if (ch == '"') {
      break;
    }
    value += ch;
  }
  return value;
}

}  // namespace

namespace app {

String buildStartSessionJson() {
  return buildStartSessionJson(app::kDoubaoRealtimeInputModeText);
}

String buildStartSessionJson(const char* inputMode) {
  String payload = "{";
  payload += "\"tts\":{";
  appendJsonStringField(payload, "speaker", app::kDoubaoRealtimeSpeaker);
  payload += ",\"audio_config\":{";
  appendJsonStringField(payload, "format", app::kDoubaoRealtimeTtsFormat);
  payload += ",\"sample_rate\":";
  payload += toStringUnsigned(app::kDoubaoRealtimeTtsSampleRate);
  payload += ",\"channel\":";
  payload += toStringUnsigned(app::kDoubaoRealtimeTtsChannels);
  payload += "}";
  payload += "},";

  payload += "\"asr\":{\"audio_info\":{";
  appendJsonStringField(payload, "format", "pcm");
  payload += ",\"sample_rate\":16000,\"channel\":1";
  payload += "}},";

  payload += "\"dialog\":{";
  appendJsonStringField(payload, "bot_name", app::kDoubaoRealtimeBotName);
  if (app::kDoubaoRealtimeSystemRole[0] != '\0') {
    payload += ",";
    appendJsonStringField(payload, "system_role", app::kDoubaoRealtimeSystemRole);
  }
  if (app::kDoubaoRealtimeSpeakingStyle[0] != '\0') {
    payload += ",";
    appendJsonStringField(payload, "speaking_style", app::kDoubaoRealtimeSpeakingStyle);
  }
  payload += ",\"dialog_id\":\"\",\"extra\":{";
  appendJsonStringField(payload,
                        "input_mod",
                        (inputMode != nullptr && inputMode[0] != '\0')
                            ? inputMode
                            : app::kDoubaoRealtimeInputModeText);
  payload += ",";
  appendJsonStringField(payload, "model", app::kDoubaoRealtimeModelVersion);
  payload += ",\"strict_audit\":true}}";
  payload += "}";
  return payload;
}

String buildChatTextQueryJson(const char* text) {
  String payload = "{";
  appendJsonStringField(payload, "content", text == nullptr ? "" : text);
  payload += "}";
  return payload;
}

struct DoubaoSession::Impl {
  String endpoint;
  String host;
  String path;
  String resourceId;
  String apiKey;
  String appId;
  String accessKey;
  String sessionPayload;
  String connectId;
  String sessionId;
  String lastError;
  String lastTerminalError;
  String lastAsrText;
  String lastTtsText;
  String lastChatText;
  String recentEventTrace;
  uint16_t port = 0;
  size_t audioBytesSent = 0;
  size_t playbackReadOffset = 0;
  bool begun = false;
  bool open = false;
  bool sessionStarted = false;
  bool asrEnded = false;
  bool connectionConfirmed = false;
  bool sessionConfirmed = false;
  bool connectionStartSent = false;
  bool sessionStartSent = false;
  bool playbackStartedPending = false;
  bool playbackFinishedPending = false;
  bool faultPending = false;
  uint32_t lastEventId = 0;
  uint32_t socketDisconnectObservedMs = 0;
  size_t totalTtsPayloadBytes = 0;
  size_t totalPlaybackSamplesProduced = 0;
  size_t ttsResponseCount = 0;
  int16_t ttsResampleTriplet[3] = {};
  size_t ttsResampleTripletCount = 0;
  std::vector<int16_t> playbackPcm16;

#if APP_HAS_DOUBAO_SOCKET
  WiFiClientSecure client;
#endif
};

DoubaoSession::DoubaoSession() : impl_(std::make_unique<Impl>()) {
  impl_->endpoint = app::kDoubaoRealtimeWsEndpoint;
  impl_->resourceId = app::kDoubaoRealtimeResourceId;
  impl_->apiKey = app::kDoubaoRealtimeApiKey;
  impl_->appId = app::kDoubaoRealtimeAppId;
  impl_->accessKey = app::kDoubaoRealtimeAccessKey;
}

DoubaoSession::~DoubaoSession() = default;

namespace {

void setFault(DoubaoSession::Impl& impl, const String& error) {
  impl.lastError = error;
  impl.lastTerminalError = error;
  impl.faultPending = true;
}

void appendDebugEventTrace(DoubaoSession::Impl& impl,
                           uint32_t eventId,
                           uint8_t serialization,
                           size_t bodySize) {
  String token = String(eventId);
  token += ":";
  token += (serialization == kSerializationJson) ? "j" : "r";
  token += "/";
  token += String(static_cast<unsigned long>(bodySize));
  if (!impl.recentEventTrace.isEmpty()) {
    impl.recentEventTrace += ">";
  }
  impl.recentEventTrace += token;
  if (impl.recentEventTrace.length() > kDebugEventTraceMaxLen) {
    const size_t overflow = impl.recentEventTrace.length() - kDebugEventTraceMaxLen;
    const int trimPos = impl.recentEventTrace.indexOf('>', static_cast<int>(overflow));
    if (trimPos >= 0) {
      impl.recentEventTrace.remove(0, trimPos + 1);
    }
  }
}

void resetRuntimeState(DoubaoSession::Impl& impl, bool clearFault, bool preservePlayback = false) {
  impl.open = false;
  impl.sessionStarted = false;
  impl.asrEnded = false;
  impl.connectionConfirmed = false;
  impl.sessionConfirmed = false;
  impl.connectionStartSent = false;
  impl.sessionStartSent = false;
  impl.audioBytesSent = 0;
  impl.socketDisconnectObservedMs = 0;
  impl.connectId = "";
  impl.sessionId = "";
  app::resetPlaybackStateForRuntimeReset(preservePlayback,
                                         impl.playbackStartedPending,
                                         impl.playbackFinishedPending,
                                         impl.playbackPcm16,
                                         impl.playbackReadOffset);
  impl.ttsResampleTripletCount = 0;
  if (clearFault) {
    impl.lastError = "";
    impl.faultPending = false;
  }
}

bool shouldWaitForServerTail(const DoubaoSession::Impl& impl, uint32_t nowMs) {
  const bool responseInFlight =
      impl.sessionStarted &&
      (impl.asrEnded || impl.playbackStartedPending || impl.lastEventId == kEventTtsSentenceStart ||
       impl.lastEventId == kEventChatResponse || impl.lastEventId == kEventChatTextQueryConfirmed ||
       impl.lastEventId == kEventChatEnded);
  return app::shouldDelaySocketClose(responseInFlight,
                                     impl.playbackFinishedPending,
                                     impl.socketDisconnectObservedMs,
                                     nowMs,
                                     kSocketTailGraceMs);
}

#if APP_HAS_DOUBAO_SOCKET
void closeSocket(DoubaoSession::Impl& impl) {
  if (impl.client.connected()) {
    impl.client.stop();
  } else {
    impl.client.flush();
  }
  resetRuntimeState(impl, false);
}

void closeSocketPreservingPlayback(DoubaoSession::Impl& impl) {
  app::finalizePlaybackStateForSocketClose(impl.playbackStartedPending,
                                           impl.playbackFinishedPending,
                                           impl.playbackPcm16,
                                           impl.playbackReadOffset);
  if (impl.client.connected()) {
    impl.client.stop();
  } else {
    impl.client.flush();
  }
  resetRuntimeState(impl, false, true);
}

bool readSocketBytes(DoubaoSession::Impl& impl,
                     uint8_t* dst,
                     size_t len,
                     String& error,
                     uint32_t timeoutMs = kSocketReadTimeoutMs) {
  size_t readLen = 0;
  uint32_t lastProgressMs = millis();

  while (readLen < len) {
    if (impl.client.available()) {
      const int chunk = impl.client.read(dst + readLen, len - readLen);
      if (chunk > 0) {
        readLen += static_cast<size_t>(chunk);
        lastProgressMs = millis();
        impl.socketDisconnectObservedMs = 0;
        continue;
      }
    }

    if (!impl.client.connected() && !impl.client.available()) {
      if (impl.socketDisconnectObservedMs == 0) {
        impl.socketDisconnectObservedMs = millis();
      }
      if (shouldWaitForServerTail(impl, millis())) {
        delay(1);
        yield();
        continue;
      }
      error = "socket_closed";
      return false;
    }

    if (millis() - lastProgressMs > timeoutMs) {
      error = "socket_read_timeout";
      return false;
    }

    delay(1);
    yield();
  }

  return true;
}

bool readSocketString(DoubaoSession::Impl& impl,
                      size_t len,
                      String& out,
                      String& error,
                      uint32_t timeoutMs = kSocketReadTimeoutMs) {
  std::vector<uint8_t> bytes(len);
  if (len > 0 && !readSocketBytes(impl, bytes.data(), bytes.size(), error, timeoutMs)) {
    return false;
  }

  out = "";
  out.reserve(len);
  for (size_t i = 0; i < len; ++i) {
    out += static_cast<char>(bytes[i]);
  }
  return true;
}

bool drainSocket(DoubaoSession::Impl& impl,
                 size_t len,
                 String& error,
                 uint32_t timeoutMs = kSocketReadTimeoutMs) {
  uint8_t scratch[128];
  size_t drained = 0;
  while (drained < len) {
    const size_t chunk = std::min(sizeof(scratch), len - drained);
    if (!readSocketBytes(impl, scratch, chunk, error, timeoutMs)) {
      return false;
    }
    drained += chunk;
  }
  return true;
}

bool sendWsFrame(DoubaoSession::Impl& impl, uint8_t opcode, const uint8_t* payload, size_t payloadLen) {
  if (!impl.open || !impl.client.connected()) {
    return false;
  }

  uint8_t header[14];
  uint8_t mask[4];
  size_t headerLen = 0;

  header[headerLen++] = static_cast<uint8_t>(0x80 | (opcode & 0x0F));
  if (payloadLen < 126) {
    header[headerLen++] = static_cast<uint8_t>(0x80 | payloadLen);
  } else if (payloadLen <= 0xFFFF) {
    header[headerLen++] = 0x80 | 126;
    header[headerLen++] = static_cast<uint8_t>((payloadLen >> 8) & 0xFF);
    header[headerLen++] = static_cast<uint8_t>(payloadLen & 0xFF);
  } else {
    header[headerLen++] = 0x80 | 127;
    for (int shift = 56; shift >= 0; shift -= 8) {
      header[headerLen++] =
          static_cast<uint8_t>((static_cast<uint64_t>(payloadLen) >> shift) & 0xFF);
    }
  }

  for (size_t i = 0; i < sizeof(mask); ++i) {
    mask[i] = static_cast<uint8_t>(random(0, 256));
    header[headerLen++] = mask[i];
  }

  if (impl.client.write(header, headerLen) != static_cast<int>(headerLen)) {
    return false;
  }

  size_t sent = 0;
  while (sent < payloadLen) {
    uint8_t chunk[128];
    const size_t count = std::min(sizeof(chunk), payloadLen - sent);
    for (size_t i = 0; i < count; ++i) {
      chunk[i] = payload[sent + i] ^ mask[(sent + i) & 0x03];
    }
    if (impl.client.write(chunk, count) != static_cast<int>(count)) {
      return false;
    }
    sent += count;
    yield();
  }

  return true;
}

bool beginMaskedWsFrame(DoubaoSession::Impl& impl, uint8_t opcode, size_t payloadLen, uint8_t mask[4]) {
  if (!impl.open || !impl.client.connected()) {
    return false;
  }

  uint8_t header[14];
  size_t headerLen = 0;

  header[headerLen++] = static_cast<uint8_t>(0x80 | (opcode & 0x0F));
  if (payloadLen < 126) {
    header[headerLen++] = static_cast<uint8_t>(0x80 | payloadLen);
  } else if (payloadLen <= 0xFFFF) {
    header[headerLen++] = 0x80 | 126;
    header[headerLen++] = static_cast<uint8_t>((payloadLen >> 8) & 0xFF);
    header[headerLen++] = static_cast<uint8_t>(payloadLen & 0xFF);
  } else {
    header[headerLen++] = 0x80 | 127;
    for (int shift = 56; shift >= 0; shift -= 8) {
      header[headerLen++] =
          static_cast<uint8_t>((static_cast<uint64_t>(payloadLen) >> shift) & 0xFF);
    }
  }

  for (size_t i = 0; i < 4; ++i) {
    mask[i] = static_cast<uint8_t>(random(0, 256));
    header[headerLen++] = mask[i];
  }

  return impl.client.write(header, headerLen) == static_cast<int>(headerLen);
}

bool writeMaskedWsPart(DoubaoSession::Impl& impl,
                       const uint8_t* data,
                       size_t len,
                       const uint8_t mask[4],
                       size_t& maskOffset) {
  size_t sent = 0;
  while (sent < len) {
    uint8_t chunk[128];
    const size_t count = std::min(sizeof(chunk), len - sent);
    for (size_t i = 0; i < count; ++i) {
      chunk[i] = data[sent + i] ^ mask[(maskOffset + i) & 0x03];
    }
    if (impl.client.write(chunk, count) != static_cast<int>(count)) {
      return false;
    }
    sent += count;
    maskOffset += count;
    yield();
  }
  return true;
}

bool sendAppFrame(DoubaoSession::Impl& impl,
                  uint8_t messageType,
                  uint8_t serialization,
                  uint32_t eventId,
                  const String* sessionId,
                  const uint8_t* payload,
                  size_t payloadLen) {
  const size_t sessionLen = sessionId == nullptr ? 0 : sessionId->length();
  const size_t totalLen = 4 + 4 + (sessionId == nullptr ? 0 : (4 + sessionLen)) + 4 + payloadLen;

  std::vector<uint8_t> buffer(totalLen);
  size_t pos = 0;
  buffer[pos++] = 0x11;
  buffer[pos++] = static_cast<uint8_t>((messageType << 4) | kFlagEvent);
  buffer[pos++] = static_cast<uint8_t>((serialization << 4) | kCompressionNone);
  buffer[pos++] = 0x00;

  appendBe32(buffer.data(), pos, eventId);
  if (sessionId != nullptr) {
    appendBe32(buffer.data(), pos, static_cast<uint32_t>(sessionLen));
    std::memcpy(buffer.data() + pos, sessionId->c_str(), sessionLen);
    pos += sessionLen;
  }

  appendBe32(buffer.data(), pos, static_cast<uint32_t>(payloadLen));
  if (payloadLen > 0) {
    std::memcpy(buffer.data() + pos, payload, payloadLen);
    pos += payloadLen;
  }

  return sendWsFrame(impl, 0x2, buffer.data(), pos);
}

bool sendJsonEvent(DoubaoSession::Impl& impl,
                   uint32_t eventId,
                   const String* sessionId,
                   const String& jsonPayload) {
  return sendAppFrame(impl,
                      kMsgTypeFullClient,
                      kSerializationJson,
                      eventId,
                      sessionId,
                      reinterpret_cast<const uint8_t*>(jsonPayload.c_str()),
                      jsonPayload.length());
}

bool sendRawEvent(DoubaoSession::Impl& impl,
                  uint32_t eventId,
                  const String* sessionId,
                  const uint8_t* payload,
                  size_t payloadLen) {
  const size_t sessionLen = sessionId == nullptr ? 0 : sessionId->length();
  const size_t totalLen = 4 + 4 + (sessionId == nullptr ? 0 : (4 + sessionLen)) + 4 + payloadLen;
  uint8_t mask[4];
  size_t maskOffset = 0;
  uint8_t appHeader[4];
  uint8_t be32[4];

  if (!beginMaskedWsFrame(impl, 0x2, totalLen, mask)) {
    return false;
  }

  appHeader[0] = 0x11;
  appHeader[1] = static_cast<uint8_t>((kMsgTypeAudioOnlyRequest << 4) | kFlagEvent);
  appHeader[2] = static_cast<uint8_t>((kSerializationRaw << 4) | kCompressionNone);
  appHeader[3] = 0x00;
  if (!writeMaskedWsPart(impl, appHeader, sizeof(appHeader), mask, maskOffset)) {
    return false;
  }

  be32[0] = static_cast<uint8_t>((eventId >> 24) & 0xFF);
  be32[1] = static_cast<uint8_t>((eventId >> 16) & 0xFF);
  be32[2] = static_cast<uint8_t>((eventId >> 8) & 0xFF);
  be32[3] = static_cast<uint8_t>(eventId & 0xFF);
  if (!writeMaskedWsPart(impl, be32, sizeof(be32), mask, maskOffset)) {
    return false;
  }

  if (sessionId != nullptr) {
    const uint32_t sessionLen32 = static_cast<uint32_t>(sessionLen);
    be32[0] = static_cast<uint8_t>((sessionLen32 >> 24) & 0xFF);
    be32[1] = static_cast<uint8_t>((sessionLen32 >> 16) & 0xFF);
    be32[2] = static_cast<uint8_t>((sessionLen32 >> 8) & 0xFF);
    be32[3] = static_cast<uint8_t>(sessionLen32 & 0xFF);
    if (!writeMaskedWsPart(impl, be32, sizeof(be32), mask, maskOffset)) {
      return false;
    }
    if (!writeMaskedWsPart(impl,
                           reinterpret_cast<const uint8_t*>(sessionId->c_str()),
                           sessionLen,
                           mask,
                           maskOffset)) {
      return false;
    }
  }

  const uint32_t payloadLen32 = static_cast<uint32_t>(payloadLen);
  be32[0] = static_cast<uint8_t>((payloadLen32 >> 24) & 0xFF);
  be32[1] = static_cast<uint8_t>((payloadLen32 >> 16) & 0xFF);
  be32[2] = static_cast<uint8_t>((payloadLen32 >> 8) & 0xFF);
  be32[3] = static_cast<uint8_t>(payloadLen32 & 0xFF);
  if (!writeMaskedWsPart(impl, be32, sizeof(be32), mask, maskOffset)) {
    return false;
  }

  if (payloadLen > 0 &&
      !writeMaskedWsPart(impl, payload, payloadLen, mask, maskOffset)) {
    return false;
  }

  return true;
}

bool sendPong(DoubaoSession::Impl& impl, const uint8_t* payload, size_t payloadLen) {
  return sendWsFrame(impl, 0xA, payload, payloadLen);
}

void appendPlaybackSample(DoubaoSession::Impl& impl, int16_t sample) {
  impl.playbackPcm16.push_back(sample);
  ++impl.totalPlaybackSamplesProduced;
}

void appendTtsAudio(DoubaoSession::Impl& impl, const uint8_t* payload, size_t payloadLen) {
  if (payload == nullptr || payloadLen < sizeof(int16_t)) {
    return;
  }

  const bool wasEmpty = impl.playbackPcm16.empty();
  impl.totalTtsPayloadBytes += payloadLen;
  ++impl.ttsResponseCount;
  const size_t sampleCount = payloadLen / sizeof(int16_t);
  for (size_t i = 0; i < sampleCount; ++i) {
    const int16_t sample = static_cast<int16_t>(
        static_cast<uint16_t>(payload[i * 2]) |
        (static_cast<uint16_t>(payload[i * 2 + 1]) << 8));

    if constexpr (kDoubaoRealtimeTtsSampleRate == kVoiceI2sBusSampleRate) {
      appendPlaybackSample(impl, sample);
      continue;
    }

    impl.ttsResampleTriplet[impl.ttsResampleTripletCount++] = sample;
    if (impl.ttsResampleTripletCount == 3) {
      appendPlaybackSample(impl, impl.ttsResampleTriplet[0]);
      appendPlaybackSample(
          impl,
          static_cast<int16_t>((static_cast<int32_t>(impl.ttsResampleTriplet[1]) +
                                static_cast<int32_t>(impl.ttsResampleTriplet[2])) /
                               2));
      impl.ttsResampleTripletCount = 0;
    }
  }

  if (wasEmpty && !impl.playbackPcm16.empty()) {
    impl.playbackStartedPending = true;
  }
}

void flushTtsResampleTail(DoubaoSession::Impl& impl) {
  if constexpr (kDoubaoRealtimeTtsSampleRate == kVoiceI2sBusSampleRate) {
    impl.ttsResampleTripletCount = 0;
    return;
  }

  if (impl.ttsResampleTripletCount == 1) {
    appendPlaybackSample(impl, impl.ttsResampleTriplet[0]);
  } else if (impl.ttsResampleTripletCount == 2) {
    appendPlaybackSample(impl, impl.ttsResampleTriplet[0]);
    appendPlaybackSample(
        impl,
        static_cast<int16_t>((static_cast<int32_t>(impl.ttsResampleTriplet[0]) +
                              static_cast<int32_t>(impl.ttsResampleTriplet[1])) /
                             2));
  }
  impl.ttsResampleTripletCount = 0;
}

String extractBestTextField(const String& json) {
  const char* candidates[] = {"content", "text", "result", "message"};
  for (const char* key : candidates) {
    const String value = extractJsonStringValue(json, key);
    if (!value.isEmpty()) {
      return value;
    }
  }
  return json;
}

bool sendPendingStartSession(DoubaoSession::Impl& impl) {
  if (!impl.open || !impl.connectionConfirmed || !impl.sessionStarted || impl.sessionStartSent ||
      impl.sessionPayload.isEmpty()) {
    return true;
  }

  if (impl.sessionId.isEmpty()) {
    impl.sessionId = makeUuidLikeId();
  }

  if (!sendJsonEvent(impl, kEventStartSession, &impl.sessionId, impl.sessionPayload)) {
    setFault(impl, "send_start_session_failed");
    closeSocket(impl);
    return false;
  }

  impl.sessionStartSent = true;
  return true;
}

bool handleAppEvent(DoubaoSession::Impl& impl,
                    uint8_t messageType,
                    uint32_t eventId,
                    const String& sessionId,
                    const String& jsonBody) {
  impl.lastEventId = eventId;
  if (messageType == kMsgTypeError) {
    const String message = extractJsonStringValue(jsonBody, "message");
    setFault(impl, message.isEmpty() ? jsonBody : message);
    return false;
  }

  switch (eventId) {
    case kEventConnectionStarted:
      impl.connectionConfirmed = true;
      return sendPendingStartSession(impl);
    case kEventConnectionFailed:
      setFault(impl, "connection_failed");
      return false;
    case kEventConnectionFinished:
      impl.connectionConfirmed = false;
      return true;
    case kEventSessionStarted:
      impl.sessionConfirmed = true;
      impl.sessionId = sessionId;
      return true;
    case kEventSessionFailed:
      setFault(impl, "session_failed");
      return false;
    case kEventSessionFinished:
      impl.sessionConfirmed = false;
      impl.sessionStarted = false;
      impl.asrEnded = false;
      impl.audioBytesSent = 0;
      return true;
    case kEventAsrInfo:
      return true;
    case kEventAsrResponse:
      impl.lastAsrText = jsonBody;
      return true;
    case kEventAsrEnded:
      if (impl.lastAsrText.isEmpty()) {
        impl.lastAsrText = jsonBody;
      }
      return true;
    case kEventChatResponse: {
      const String content = extractJsonStringValue(jsonBody, "content");
      appendChatTextFragment(impl.lastChatText, content.isEmpty() ? jsonBody : content);
      return true;
    }
    case kEventChatEnded:
      return true;
    case kEventTtsSentenceStart:
      impl.lastTtsText = extractBestTextField(jsonBody);
      return true;
    case kEventTtsEnded:
      flushTtsResampleTail(impl);
      impl.playbackFinishedPending = true;
      return true;
    case kEventDialogCommonError: {
      const String message = extractJsonStringValue(jsonBody, "message");
      setFault(impl, message.isEmpty() ? String("dialog_common_error") : message);
      return false;
    }
    default:
      return true;
  }
}

bool processBinaryMessage(DoubaoSession::Impl& impl, size_t wsPayloadLen, String& error) {
  if (wsPayloadLen < 12) {
    error = "short_realtime_frame";
    return false;
  }

  uint8_t appHeader[4];
  if (!readSocketBytes(impl, appHeader, sizeof(appHeader), error)) {
    return false;
  }
  size_t remaining = wsPayloadLen - sizeof(appHeader);

  const uint8_t messageType = appHeader[1] >> 4;
  const uint8_t flags = appHeader[1] & 0x0F;
  const uint8_t serialization = appHeader[2] >> 4;
  const uint8_t compression = appHeader[2] & 0x0F;

  if (compression != kCompressionNone) {
    error = "compressed_frame_unsupported";
    return false;
  }

  uint32_t eventId = 0;
  if (flags == kFlagEvent) {
    uint8_t eventBytes[4];
    if (!readSocketBytes(impl, eventBytes, sizeof(eventBytes), error)) {
      return false;
    }
    eventId = readBe32(eventBytes);
    remaining -= sizeof(eventBytes);
  }

  String sessionId;
  if (eventId >= 100) {
    uint8_t sessionSizeBytes[4];
    if (!readSocketBytes(impl, sessionSizeBytes, sizeof(sessionSizeBytes), error)) {
      return false;
    }
    const uint32_t sessionSize = readBe32(sessionSizeBytes);
    remaining -= sizeof(sessionSizeBytes);
    if (sessionSize > remaining) {
      error = "invalid_session_size";
      return false;
    }
    if (!readSocketString(impl, sessionSize, sessionId, error)) {
      return false;
    }
    remaining -= sessionSize;
  }

  uint8_t bodySizeBytes[4];
  if (!readSocketBytes(impl, bodySizeBytes, sizeof(bodySizeBytes), error)) {
    return false;
  }
  const uint32_t bodySize = readBe32(bodySizeBytes);
  remaining -= sizeof(bodySizeBytes);
  if (bodySize > remaining) {
    error = "invalid_payload_size";
    return false;
  }

  String jsonBody;
  if (serialization == kSerializationJson) {
    if (!readSocketString(impl, bodySize, jsonBody, error)) {
      return false;
    }
  } else {
    std::vector<uint8_t> rawBody(bodySize);
    if (bodySize > 0 && !readSocketBytes(impl, rawBody.data(), rawBody.size(), error)) {
      return false;
    }
    if (eventId == kEventTtsResponse && !rawBody.empty()) {
      appendTtsAudio(impl, rawBody.data(), rawBody.size());
    }
  }
  remaining -= bodySize;
  appendDebugEventTrace(impl, eventId, serialization, bodySize);

  if (remaining > 0 && !drainSocket(impl, remaining, error)) {
    return false;
  }

  return handleAppEvent(impl, messageType, eventId, sessionId, jsonBody);
}

bool processOneWebSocketFrame(DoubaoSession::Impl& impl, String& error) {
  uint8_t header[2];
  if (!readSocketBytes(impl, header, sizeof(header), error)) {
    return false;
  }

  const bool masked = (header[1] & 0x80) != 0;
  uint64_t payloadLen = header[1] & 0x7F;
  const uint8_t opcode = header[0] & 0x0F;

  if (payloadLen == 126) {
    uint8_t ext[2];
    if (!readSocketBytes(impl, ext, sizeof(ext), error)) {
      return false;
    }
    payloadLen = readBe16(ext);
  } else if (payloadLen == 127) {
    uint8_t ext[8];
    if (!readSocketBytes(impl, ext, sizeof(ext), error)) {
      return false;
    }
    payloadLen = 0;
    for (size_t i = 0; i < sizeof(ext); ++i) {
      payloadLen = (payloadLen << 8) | ext[i];
    }
  }

  if (masked) {
    error = "masked_server_frame";
    return false;
  }

  if (opcode == 0x8) {
    appendDebugEventTrace(impl, 9008, kSerializationRaw, static_cast<size_t>(payloadLen));
    if (payloadLen > 0 && !drainSocket(impl, static_cast<size_t>(payloadLen), error)) {
      return false;
    }
    if (app::shouldPreservePlaybackOnSocketClose(impl.playbackStartedPending,
                                                 impl.playbackFinishedPending,
                                                 impl.playbackPcm16,
                                                 impl.playbackReadOffset)) {
      closeSocketPreservingPlayback(impl);
      return true;
    }
    error = "server_closed";
    return false;
  }

  if (opcode == 0x9) {
    std::vector<uint8_t> pingPayload(payloadLen);
    if (payloadLen > 0 &&
        !readSocketBytes(impl, pingPayload.data(), pingPayload.size(), error)) {
      return false;
    }
    return sendPong(impl,
                    pingPayload.empty() ? nullptr : pingPayload.data(),
                    pingPayload.size());
  }

  if (opcode == 0x1) {
    return drainSocket(impl, static_cast<size_t>(payloadLen), error);
  }

  if (opcode == 0x2) {
    return processBinaryMessage(impl, static_cast<size_t>(payloadLen), error);
  }

  if (payloadLen > 0) {
    return drainSocket(impl, static_cast<size_t>(payloadLen), error);
  }
  return true;
}

bool performWebSocketHandshake(DoubaoSession::Impl& impl, String& error) {
  impl.client.stop();
  impl.client.setInsecure();
  impl.client.setTimeout(kSocketConnectTimeoutMs);
  impl.client.setHandshakeTimeout((kSocketConnectTimeoutMs + 999) / 1000);

  if (!impl.client.connect(impl.host.c_str(), impl.port)) {
    char tlsError[128] = {};
    const int tlsCode = impl.client.lastError(tlsError, sizeof(tlsError));
#if defined(ESP_PLATFORM)
    const size_t largestBlock = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
    error = "tls_connect_failed heap=" + String(ESP.getFreeHeap()) +
            " largest=" + String(largestBlock) + " code=" + String(tlsCode) +
            " msg=" + String(tlsError);
#else
    error = "tls_connect_failed code=" + String(tlsCode) + " msg=" + String(tlsError);
#endif
    return false;
  }

  impl.client.setTimeout(
      app::webSocketReadTimeoutMs(false, kSocketConnectTimeoutMs, kSocketReadTimeoutMs));

  const String wsKey = makeWebSocketKey();
  impl.connectId = makeUuidLikeId();

  String request;
  request.reserve(512);
  request += "GET ";
  request += impl.path;
  request += " HTTP/1.1\r\n";
  request += "Host: ";
  request += impl.host;
  request += "\r\n";
  request += "Upgrade: websocket\r\n";
  request += "Connection: Upgrade\r\n";
  request += "Sec-WebSocket-Key: ";
  request += wsKey;
  request += "\r\n";
  request += "Sec-WebSocket-Version: 13\r\n";
  request += "User-Agent: ";
  request += kRealtimeUserAgent;
  request += "\r\n";
  request += "X-Api-App-ID: ";
  request += impl.appId;
  request += "\r\n";
  request += "X-Api-Access-Key: ";
  request += impl.accessKey;
  request += "\r\n";
  request += "X-Api-Resource-Id: ";
  request += impl.resourceId;
  request += "\r\n";
  request += "X-Api-App-Key: ";
  request += impl.apiKey;
  request += "\r\n";
  request += "X-Api-Connect-Id: ";
  request += impl.connectId;
  request += "\r\n\r\n";

  if (impl.client.print(request) != static_cast<int>(request.length())) {
    error = "handshake_write_failed";
    impl.client.stop();
    return false;
  }

  String statusLine = impl.client.readStringUntil('\n');
  statusLine.trim();
  if (!statusLine.startsWith("HTTP/1.")) {
    error = "invalid_handshake_status raw=" + statusLine;
    impl.client.stop();
    return false;
  }

  const int firstSpace = statusLine.indexOf(' ');
  const int secondSpace = statusLine.indexOf(' ', firstSpace + 1);
  if (firstSpace < 0 || secondSpace < 0) {
    error = "bad_handshake_status";
    impl.client.stop();
    return false;
  }

  const int statusCode = statusLine.substring(firstSpace + 1, secondSpace).toInt();
  while (impl.client.connected()) {
    String line = impl.client.readStringUntil('\n');
    line.trim();
    if (line.isEmpty()) {
      break;
    }
  }

  if (statusCode != 101) {
    error = "ws_handshake_http_" + String(statusCode);
    impl.client.stop();
    return false;
  }

  impl.client.setTimeout(
      app::webSocketReadTimeoutMs(true, kSocketConnectTimeoutMs, kSocketReadTimeoutMs));
  impl.open = true;
  return true;
}
#endif

}  // namespace

bool DoubaoSession::begin() {
  impl_->begun = !impl_->endpoint.isEmpty() && !impl_->resourceId.isEmpty() &&
                 !impl_->apiKey.isEmpty() && !impl_->appId.isEmpty() && !impl_->accessKey.isEmpty() &&
                 parseWebSocketEndpoint(impl_->endpoint, impl_->host, impl_->port, impl_->path);
  return impl_->begun;
}

bool DoubaoSession::open() {
  if (!impl_->begun && !begin()) {
    return false;
  }

#if !APP_HAS_DOUBAO_SOCKET
  setFault(*impl_, "socket_backend_unavailable");
  return false;
#else
  if (impl_->open && impl_->client.connected()) {
    return true;
  }

  resetRuntimeState(*impl_, true);
  String error;
  if (!performWebSocketHandshake(*impl_, error)) {
    setFault(*impl_, error);
    return false;
  }

  if (!sendJsonEvent(*impl_, kEventStartConnection, nullptr, "{}")) {
    setFault(*impl_, "send_start_connection_failed");
    closeSocket(*impl_);
    return false;
  }

  impl_->connectionStartSent = true;
  return true;
#endif
}

bool DoubaoSession::startSession() {
  return startSession(app::kDoubaoRealtimeInputModeText);
}

bool DoubaoSession::startSession(const char* inputMode) {
  impl_->sessionPayload = buildStartSessionJson(inputMode);
  impl_->sessionStarted = !impl_->sessionPayload.isEmpty();
  impl_->asrEnded = false;
  impl_->audioBytesSent = 0;
  impl_->sessionConfirmed = false;
  impl_->sessionStartSent = false;
  impl_->playbackStartedPending = false;
  impl_->playbackFinishedPending = false;
  impl_->playbackPcm16.clear();
  impl_->playbackReadOffset = 0;
  impl_->ttsResampleTripletCount = 0;
  impl_->lastEventId = 0;
  impl_->totalTtsPayloadBytes = 0;
  impl_->totalPlaybackSamplesProduced = 0;
  impl_->ttsResponseCount = 0;
  impl_->lastTerminalError = "";
  impl_->lastAsrText = "";
  impl_->lastTtsText = "";
  impl_->lastChatText = "";
  impl_->recentEventTrace = "";

  if (!impl_->sessionStarted) {
    return false;
  }
  if (!open()) {
    return false;
  }

#if APP_HAS_DOUBAO_SOCKET
  if (impl_->connectionConfirmed && !sendPendingStartSession(*impl_)) {
    return false;
  }
#endif
  return true;
}

bool DoubaoSession::sendTextQuery(const String& text) {
#if !APP_HAS_DOUBAO_SOCKET
  (void)text;
  return false;
#else
  if (text.isEmpty()) {
    return false;
  }

  if (!startSession(app::kDoubaoRealtimeInputModeText)) {
    return false;
  }

  const uint32_t startMs = millis();
  while (!impl_->sessionConfirmed) {
    if (impl_->faultPending) {
      return false;
    }
    if (millis() - startMs >= kSessionStartTimeoutMs) {
      setFault(*impl_, "session_confirm_timeout");
      closeSocket(*impl_);
      return false;
    }
    poll();
    delay(1);
    yield();
  }

  const String payload = buildChatTextQueryJson(text.c_str());
  if (!sendJsonEvent(*impl_, kEventChatTextQuery, &impl_->sessionId, payload)) {
    setFault(*impl_, "send_text_query_failed");
    closeSocket(*impl_);
    return false;
  }

  return true;
#endif
}

bool DoubaoSession::sendAudioChunk(const uint8_t* data, size_t len) {
  if (!impl_->sessionStarted || !impl_->sessionConfirmed || impl_->asrEnded || data == nullptr || len == 0) {
    return false;
  }

#if !APP_HAS_DOUBAO_SOCKET
  return false;
#else
  if (!sendRawEvent(*impl_, kEventTaskRequest, &impl_->sessionId, data, len)) {
    setFault(*impl_, "send_audio_failed");
    closeSocket(*impl_);
    return false;
  }
  impl_->audioBytesSent += len;
  return true;
#endif
}

bool DoubaoSession::endAsr() {
  if (!impl_->sessionStarted || !impl_->sessionConfirmed || impl_->asrEnded || impl_->audioBytesSent == 0) {
    return false;
  }

#if !APP_HAS_DOUBAO_SOCKET
  return false;
#else
  if (!sendJsonEvent(*impl_, kEventEndAsr, &impl_->sessionId, "{}")) {
    setFault(*impl_, "send_end_asr_failed");
    closeSocket(*impl_);
    return false;
  }
  impl_->asrEnded = true;
  return true;
#endif
}

void DoubaoSession::poll() {
#if APP_HAS_DOUBAO_SOCKET
  if (!impl_->open) {
    return;
  }

  if (!impl_->client.connected() && !impl_->client.available()) {
    if (impl_->socketDisconnectObservedMs == 0) {
      impl_->socketDisconnectObservedMs = millis();
    }
    if (shouldWaitForServerTail(*impl_, millis())) {
      return;
    }
    if (app::shouldPreservePlaybackOnSocketClose(impl_->playbackStartedPending,
                                                 impl_->playbackFinishedPending,
                                                 impl_->playbackPcm16,
                                                 impl_->playbackReadOffset)) {
      closeSocketPreservingPlayback(*impl_);
      return;
    }
    setFault(*impl_, "socket_closed");
    closeSocket(*impl_);
    return;
  }

  while (impl_->client.available()) {
    impl_->socketDisconnectObservedMs = 0;
    String error;
    if (!processOneWebSocketFrame(*impl_, error)) {
      if (error.isEmpty()) {
        error = "socket_processing_failed";
      }
      setFault(*impl_, error);
      closeSocket(*impl_);
      return;
    }
  }

  if (impl_->connectionConfirmed && impl_->sessionStarted && !impl_->sessionStartSent) {
    sendPendingStartSession(*impl_);
  }
#endif
}

void DoubaoSession::close() {
#if APP_HAS_DOUBAO_SOCKET
  if (impl_->open && impl_->client.connected()) {
    if (impl_->sessionConfirmed && !impl_->sessionId.isEmpty()) {
      sendJsonEvent(*impl_, kEventFinishSession, &impl_->sessionId, "{}");
    }
    if (impl_->connectionConfirmed) {
      sendJsonEvent(*impl_, kEventFinishConnection, nullptr, "{}");
    }
    delay(10);
    yield();
    impl_->client.stop();
  }
#endif
  resetRuntimeState(*impl_, true);
  impl_->sessionPayload = "";
}

void DoubaoSession::markConnectionConfirmed() {
  impl_->connectionConfirmed = true;
}

void DoubaoSession::markSessionConfirmed() {
  impl_->sessionConfirmed = true;
}

bool DoubaoSession::takePlaybackStarted() {
  if (!impl_->playbackStartedPending) {
    return false;
  }
  impl_->playbackStartedPending = false;
  return true;
}

bool DoubaoSession::takePlaybackFinished() {
  if (!impl_->playbackFinishedPending) {
    return false;
  }
  if (pendingPlaybackSamples() > 0) {
    return false;
  }
  impl_->playbackFinishedPending = false;
  return true;
}

bool DoubaoSession::takeFault(String* error) {
  if (!impl_->faultPending) {
    return false;
  }
  if (error != nullptr) {
    *error = impl_->lastError;
  }
  impl_->faultPending = false;
  return true;
}

bool DoubaoSession::consumePlaybackPcm16(std::vector<int16_t>& out, size_t maxSamples) {
  out.clear();
  const size_t available = pendingPlaybackSamples();
  if (available == 0 || maxSamples == 0) {
    return false;
  }

  const size_t sampleCount = std::min(maxSamples, available);
  out.insert(out.end(),
             impl_->playbackPcm16.begin() + static_cast<long long>(impl_->playbackReadOffset),
             impl_->playbackPcm16.begin() +
                 static_cast<long long>(impl_->playbackReadOffset + sampleCount));
  impl_->playbackReadOffset += sampleCount;

  if (impl_->playbackReadOffset >= impl_->playbackPcm16.size()) {
    impl_->playbackPcm16.clear();
    impl_->playbackReadOffset = 0;
  } else if (impl_->playbackReadOffset > 1024 &&
             impl_->playbackReadOffset * 2 >= impl_->playbackPcm16.size()) {
    impl_->playbackPcm16.erase(
        impl_->playbackPcm16.begin(),
        impl_->playbackPcm16.begin() + static_cast<long long>(impl_->playbackReadOffset));
    impl_->playbackReadOffset = 0;
  }

  return true;
}

DoubaoDebugSnapshot DoubaoSession::debugSnapshot() const {
  DoubaoDebugSnapshot snapshot;
  snapshot.open = impl_->open;
  snapshot.sessionStarted = impl_->sessionStarted;
  snapshot.asrEnded = impl_->asrEnded;
  snapshot.connectionConfirmed = impl_->connectionConfirmed;
  snapshot.sessionConfirmed = impl_->sessionConfirmed;
  snapshot.playbackStartedPending = impl_->playbackStartedPending;
  snapshot.playbackFinishedPending = impl_->playbackFinishedPending;
  snapshot.audioBytesSent = impl_->audioBytesSent;
  snapshot.pendingPlaybackSamples = pendingPlaybackSamples();
  snapshot.playbackReadOffset = impl_->playbackReadOffset;
  snapshot.totalTtsPayloadBytes = impl_->totalTtsPayloadBytes;
  snapshot.totalPlaybackSamplesProduced = impl_->totalPlaybackSamplesProduced;
  snapshot.ttsResponseCount = impl_->ttsResponseCount;
  snapshot.lastEventId = impl_->lastEventId;
  snapshot.lastError = impl_->lastError;
  snapshot.lastTerminalError = impl_->lastTerminalError;
  snapshot.lastAsrText = impl_->lastAsrText;
  snapshot.lastTtsText = impl_->lastTtsText;
  snapshot.lastChatText = impl_->lastChatText;
  snapshot.recentEventTrace = impl_->recentEventTrace;
  return snapshot;
}

const String& DoubaoSession::endpoint() const {
  return impl_->endpoint;
}

const String& DoubaoSession::resourceId() const {
  return impl_->resourceId;
}

const String& DoubaoSession::apiKey() const {
  return impl_->apiKey;
}

const String& DoubaoSession::appId() const {
  return impl_->appId;
}

const String& DoubaoSession::accessKey() const {
  return impl_->accessKey;
}

const String& DoubaoSession::sessionPayload() const {
  return impl_->sessionPayload;
}

size_t DoubaoSession::audioBytesSent() const {
  return impl_->audioBytesSent;
}

size_t DoubaoSession::pendingPlaybackSamples() const {
  if (impl_->playbackReadOffset >= impl_->playbackPcm16.size()) {
    return 0;
  }
  return impl_->playbackPcm16.size() - impl_->playbackReadOffset;
}

bool DoubaoSession::isBegun() const {
  return impl_->begun;
}

bool DoubaoSession::isOpen() const {
  return impl_->open;
}

bool DoubaoSession::isSessionStarted() const {
  return impl_->sessionStarted;
}

bool DoubaoSession::isAsrEnded() const {
  return impl_->asrEnded;
}

bool DoubaoSession::isConnectionConfirmed() const {
  return impl_->connectionConfirmed;
}

bool DoubaoSession::isSessionConfirmed() const {
  return impl_->sessionConfirmed;
}

}  // namespace app
