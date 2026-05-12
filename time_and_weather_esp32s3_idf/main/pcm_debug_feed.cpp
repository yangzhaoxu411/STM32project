#include "pcm_debug_feed.h"

namespace app {

namespace {

int hexDigitValue(char ch) {
  if (ch >= '0' && ch <= '9') return ch - '0';
  if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
  if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
  return -1;
}

void setError(std::string* error, const char* text) {
  if (error != nullptr) {
    *error = text;
  }
}

}  // namespace

bool decodePcm16LeHex(std::string_view hex, std::vector<int16_t>& out, std::string* error) {
  out.clear();
  setError(error, "");

  if (hex.empty()) {
    return true;
  }

  if ((hex.size() % 4U) != 0U) {
    setError(error, "invalid_length");
    return false;
  }

  out.reserve(hex.size() / 4U);
  for (size_t offset = 0; offset < hex.size(); offset += 4U) {
    const int hi0 = hexDigitValue(hex[offset]);
    const int lo0 = hexDigitValue(hex[offset + 1U]);
    const int hi1 = hexDigitValue(hex[offset + 2U]);
    const int lo1 = hexDigitValue(hex[offset + 3U]);
    if (hi0 < 0 || lo0 < 0 || hi1 < 0 || lo1 < 0) {
      out.clear();
      setError(error, "invalid_hex");
      return false;
    }

    const uint8_t byte0 = static_cast<uint8_t>((hi0 << 4) | lo0);
    const uint8_t byte1 = static_cast<uint8_t>((hi1 << 4) | lo1);
    const uint16_t word = static_cast<uint16_t>(byte0) |
                          (static_cast<uint16_t>(byte1) << 8);
    out.push_back(static_cast<int16_t>(word));
  }

  return true;
}

}  // namespace app
