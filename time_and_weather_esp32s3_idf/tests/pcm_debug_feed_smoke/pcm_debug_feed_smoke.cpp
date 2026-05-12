#include "../../main/pcm_debug_feed.h"

#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

namespace {

void check(bool condition, const char* label) {
  if (!condition) {
    std::cerr << "CHECK FAILED: " << label << '\n';
    std::abort();
  }
}

}  // namespace

int main() {
  std::vector<int16_t> samples;
  std::string error;

  check(app::decodePcm16LeHex("0100FF7F0080", samples, &error), "decode valid pcm16 hex");
  check(samples.size() == 3, "decoded sample count");
  check(samples[0] == 1, "decoded first sample");
  check(samples[1] == 32767, "decoded second sample");
  check(samples[2] == static_cast<int16_t>(0x8000), "decoded third sample");

  samples.clear();
  error.clear();
  check(!app::decodePcm16LeHex("ABC", samples, &error), "reject odd-length hex");
  check(!error.empty(), "odd-length hex reports error");

  samples.clear();
  error.clear();
  check(!app::decodePcm16LeHex("00GG", samples, &error), "reject invalid hex digit");
  check(!error.empty(), "invalid digit reports error");

  samples.clear();
  error.clear();
  check(app::decodePcm16LeHex("", samples, &error), "decode empty payload");
  check(samples.empty(), "empty payload returns no samples");

  return 0;
}
