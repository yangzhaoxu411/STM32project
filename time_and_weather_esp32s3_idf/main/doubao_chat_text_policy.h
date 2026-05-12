#pragma once

#if __has_include(<Arduino.h>)
#include <Arduino.h>
#else
#include <string>
using String = std::string;
#endif

namespace app {

inline bool isPunctuationOnlyText(const String& text) {
  for (size_t i = 0; i < text.length(); ++i) {
    const char ch = text[i];
    switch (ch) {
      case ' ':
      case '\t':
      case '\r':
      case '\n':
      case '.':
      case ',':
      case '!':
      case '?':
      case ';':
      case ':':
      case '"':
      case '\'':
      case '(':
      case ')':
      case '[':
      case ']':
      case '{':
      case '}':
      case '<':
      case '>':
      case '-':
      case '_':
      case '+':
      case '=':
      case '/':
      case '\\':
      case '|':
      case '*':
      case '#':
      case '@':
      case '&':
      case '%':
      case '$':
      case '^':
      case '~':
      case '`':
        continue;
      default:
        return false;
    }
  }
  return true;
}

inline void appendChatTextFragment(String& accumulated, const String& fragment) {
  if (fragment.empty()) {
    return;
  }

  if (accumulated.empty()) {
    accumulated = fragment;
    return;
  }

  if (fragment == accumulated) {
    return;
  }

  if (fragment.length() > accumulated.length()) {
    bool accumulatedIsPrefix = true;
    for (size_t i = 0; i < accumulated.length(); ++i) {
      if (fragment[i] != accumulated[i]) {
        accumulatedIsPrefix = false;
        break;
      }
    }
    if (accumulatedIsPrefix) {
      accumulated = fragment;
      return;
    }
  }

  if (accumulated.length() >= fragment.length()) {
    bool fragmentAlreadyAtTail = true;
    const size_t offset = accumulated.length() - fragment.length();
    for (size_t i = 0; i < fragment.length(); ++i) {
      if (accumulated[offset + i] != fragment[i]) {
        fragmentAlreadyAtTail = false;
        break;
      }
    }
    if (fragmentAlreadyAtTail) {
      return;
    }
  }

  accumulated += fragment;
}

inline bool shouldUseLocalChatTtsFallback(const String& chatText, size_t ttsResponses) {
  return ttsResponses == 0 && !chatText.empty() && !isPunctuationOnlyText(chatText);
}

}  // namespace app
