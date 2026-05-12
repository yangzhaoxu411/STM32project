#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>

namespace app {

class EspSrFrontend {
 public:
  EspSrFrontend();
  ~EspSrFrontend();

  EspSrFrontend(const EspSrFrontend&) = delete;
  EspSrFrontend& operator=(const EspSrFrontend&) = delete;

  bool begin();
  bool feed(const int16_t* samples, size_t sampleCount);
  bool wakeWordHit() const;
  bool voiceActive() const;
  size_t requiredSamplesPerFeed() const;
  uint32_t sampleRate() const;
  int wakeWordIndex() const;
  float dataVolumeDb() const;
  int fetchRetValue() const;

 private:
  struct Impl;
  static void destroyEspSr(Impl& impl);
  std::unique_ptr<Impl> impl_;
};

}  // namespace app
