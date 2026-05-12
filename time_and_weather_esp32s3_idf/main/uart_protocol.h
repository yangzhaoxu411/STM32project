#pragma once

#include <Arduino.h>

namespace app {

enum class VoiceMode;
enum class VoiceSource;
enum class VoiceState;

constexpr size_t kMaxFrameFields = 20;

enum class FrameType {
  Request,
  Response,
  Event,
  Error,
  Invalid
};

struct KeyValueField {
  String key;
  String value;
};

struct ParsedFrame {
  FrameType type = FrameType::Invalid;
  String name;
  KeyValueField fields[kMaxFrameFields];
  size_t fieldCount = 0;
};

bool parseFrame(const String& line, ParsedFrame& out);
String getField(const ParsedFrame& frame, const String& key);
bool hasField(const ParsedFrame& frame, const String& key);
String encodeResponse(const String& name, const String& id = "");
String encodeError(const String& name, const String& code, const String& id = "");
String encodeEvent(const String& name, const KeyValueField* fields, size_t count);
bool isAiRequestName(const String& name);
bool isAiEventName(const String& name);
String encodeAiStateEvent(const String& state, const String& mode = "",
                          const String& source = "");
String encodeAiStateEvent(VoiceState state, VoiceMode mode, VoiceSource source);
String urlEncodeValue(const String& value);
String urlDecodeValue(const String& value);

}  // namespace app
