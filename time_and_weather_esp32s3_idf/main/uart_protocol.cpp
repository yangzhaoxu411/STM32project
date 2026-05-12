#include "uart_protocol.h"

#include <ctype.h>
#include <stdlib.h>

#include "voice_state.h"

namespace app {

namespace {

FrameType parseTypeToken(const String& token) {
  if (token == "REQ") return FrameType::Request;
  if (token == "RSP") return FrameType::Response;
  if (token == "EVT") return FrameType::Event;
  if (token == "ERR") return FrameType::Error;
  return FrameType::Invalid;
}

int hexDigitValue(char ch) {
  if (ch >= '0' && ch <= '9') return ch - '0';
  if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
  if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
  return -1;
}

void appendField(String& line, const String& key, const String& value) {
  line += "|";
  line += key;
  line += "=";
  line += urlEncodeValue(value);
}

}  // namespace

bool parseFrame(const String& line, ParsedFrame& out) {
  out = ParsedFrame();
  ParsedFrame parsed;
  String text = line;
  if (text.length() > 0 && text[text.length() - 1] == '\r') {
    text.remove(text.length() - 1);
  }

  const int firstSep = text.indexOf('|');
  if (firstSep < 0) return false;

  parsed.type = parseTypeToken(text.substring(0, firstSep));
  if (parsed.type == FrameType::Invalid) return false;

  const int secondSep = text.indexOf('|', firstSep + 1);
  if (secondSep < 0) {
    parsed.name = text.substring(firstSep + 1);
    if (parsed.name.isEmpty()) return false;
    out = parsed;
    return true;
  }

  parsed.name = text.substring(firstSep + 1, secondSep);
  if (parsed.name.isEmpty()) return false;

  int cursor = secondSep + 1;
  while (cursor <= text.length()) {
    const int nextSep = text.indexOf('|', cursor);
    const String token = nextSep < 0 ? text.substring(cursor) : text.substring(cursor, nextSep);
    if (token.isEmpty()) return false;

    const int eq = token.indexOf('=');
    if (eq <= 0) return false;
    if (parsed.fieldCount >= kMaxFrameFields) return false;

    KeyValueField& field = parsed.fields[parsed.fieldCount];
    field.key = token.substring(0, eq);
    if (field.key.isEmpty()) return false;
    field.value = urlDecodeValue(token.substring(eq + 1));
    parsed.fieldCount++;

    if (nextSep < 0) {
      out = parsed;
      return true;
    }
    cursor = nextSep + 1;
  }

  return false;
}

String getField(const ParsedFrame& frame, const String& key) {
  for (size_t i = 0; i < frame.fieldCount; ++i) {
    if (frame.fields[i].key == key) return frame.fields[i].value;
  }
  return "";
}

String encodeResponse(const String& name, const String& id) {
  String line = "RSP|";
  line += name;
  line += "|ok=1";
  if (!id.isEmpty()) appendField(line, "id", id);
  return line;
}

String encodeError(const String& name, const String& code, const String& id) {
  String line = "ERR|";
  line += name;
  if (!id.isEmpty()) appendField(line, "id", id);
  appendField(line, "code", code);
  return line;
}

String encodeEvent(const String& name, const KeyValueField* fields, size_t count) {
  if (count > kMaxFrameFields) {
    count = kMaxFrameFields;
  }
  String line = "EVT|";
  line += name;
  for (size_t i = 0; i < count; ++i) {
    appendField(line, fields[i].key, fields[i].value);
  }
  return line;
}

bool isAiRequestName(const String& name) {
  return name == "AI_START" || name == "AI_STOP" || name == "AI_ABORT" ||
         name == "AI_STATUS" || name == "AI_DEBUG_BEEP" || name == "AI_DEBUG_MIC" ||
         name == "AI_DEBUG_FEED_PCM" || name == "AI_DEBUG_CLOUD" ||
         name == "AI_DEBUG_TEXT";
}

bool isAiEventName(const String& name) {
  return name == "AI";
}

String encodeAiStateEvent(const String& state, const String& mode, const String& source) {
  KeyValueField fields[3];
  size_t count = 0;
  fields[count++] = {"state", state};
  if (!mode.isEmpty()) {
    fields[count++] = {"mode", mode};
  }
  if (!source.isEmpty()) {
    fields[count++] = {"source", source};
  }
  return encodeEvent("AI", fields, count);
}

String encodeAiStateEvent(VoiceState state, VoiceMode mode, VoiceSource source) {
  const char* stateText = voiceStateWireText(state);
  if (state == VoiceState::ListeningSingle || state == VoiceState::ListeningChat) {
    stateText = "listening";
  }
  const String modeText = mode == VoiceMode::Unknown ? "" : voiceModeWireText(mode);
  const String sourceText = source == VoiceSource::None ? "" : voiceSourceWireText(source);
  return encodeAiStateEvent(stateText, modeText, sourceText);
}

String urlEncodeValue(const String& value) {
  String out;
  const char* hex = "0123456789ABCDEF";
  for (size_t i = 0; i < value.length(); ++i) {
    const unsigned char ch = static_cast<unsigned char>(value[i]);
    if (isalnum(ch) || ch == '-' || ch == '_' || ch == '.' || ch == '~') {
      out += static_cast<char>(ch);
    } else {
      out += '%';
      out += hex[(ch >> 4) & 0x0F];
      out += hex[ch & 0x0F];
    }
  }
  return out;
}

String urlDecodeValue(const String& value) {
  String out;
  for (size_t i = 0; i < value.length(); ++i) {
    const char ch = value[i];
    if (ch == '%' && i + 2 < value.length()) {
      const int hi = hexDigitValue(value[i + 1]);
      const int lo = hexDigitValue(value[i + 2]);
      if (hi >= 0 && lo >= 0) {
        out += static_cast<char>((hi << 4) | lo);
        i += 2;
        continue;
      }
    }
    out += ch;
  }
  return out;
}

bool hasField(const ParsedFrame& frame, const String& key) {
  for (size_t i = 0; i < frame.fieldCount; ++i) {
    if (frame.fields[i].key == key) return true;
  }
  return false;
}

}  // namespace app
