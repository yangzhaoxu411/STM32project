#include "esp_sr_frontend.h"

#include "voice_config.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <vector>

#if defined(ESP_PLATFORM) && __has_include(<esp_afe_config.h>) && \
    __has_include(<esp_afe_sr_iface.h>) && __has_include(<esp_afe_sr_models.h>) && \
    __has_include(<esp_wn_iface.h>)
#define APP_HAS_ESP_SR 1
#include <esp_afe_config.h>
#include <esp_afe_sr_iface.h>
#include <esp_afe_sr_models.h>
#include <esp_wn_iface.h>
#elif defined(ESP_PLATFORM)
#error "ESP-SR headers unavailable for ESP build; check esp-sr dependency/configuration."
#else
#define APP_HAS_ESP_SR 0
#endif

namespace app {

struct EspSrFrontend::Impl {
  bool begun = false;
  bool wakeWordHit = false;
  bool voiceActive = false;
  size_t requiredSamplesPerFeed = 160;
  uint32_t sampleRate = kVoiceInputSampleRate;
  int wakeWordIndex = 0;
  float dataVolumeDb = 0.0f;
  int fetchRetValue = 0;
  std::vector<int16_t> bufferedSamples;

#if APP_HAS_ESP_SR
  srmodel_list_t* models = nullptr;
  afe_config_t* afeConfig = nullptr;
  const esp_afe_sr_iface_t* afeInterface = nullptr;
  esp_afe_sr_data_t* afeData = nullptr;
  bool usingEspSr = false;
#endif
};

namespace {

#if APP_HAS_ESP_SR
constexpr char kSrModelPartitionLabel[] = "model";
constexpr float kWakeNetThreshold = 0.22f;
#endif

}  // namespace

EspSrFrontend::EspSrFrontend() : impl_(std::make_unique<Impl>()) {}

void EspSrFrontend::destroyEspSr(Impl& impl) {
#if APP_HAS_ESP_SR
  if (impl.afeInterface != nullptr && impl.afeData != nullptr && impl.afeInterface->destroy != nullptr) {
    impl.afeInterface->destroy(impl.afeData);
  }
  impl.afeData = nullptr;
  impl.afeInterface = nullptr;

  if (impl.models != nullptr) {
    esp_srmodel_deinit(impl.models);
  }
  impl.models = nullptr;

  if (impl.afeConfig != nullptr) {
    afe_config_free(impl.afeConfig);
  }
  impl.afeConfig = nullptr;
  impl.usingEspSr = false;
#else
  (void)impl;
#endif
}

EspSrFrontend::~EspSrFrontend() {
  destroyEspSr(*impl_);
}

bool EspSrFrontend::begin() {
  impl_->wakeWordHit = false;
  impl_->voiceActive = false;
  impl_->wakeWordIndex = 0;
  impl_->dataVolumeDb = 0.0f;
  impl_->fetchRetValue = 0;
  impl_->bufferedSamples.clear();
  impl_->begun = false;

#if APP_HAS_ESP_SR
  destroyEspSr(*impl_);

  impl_->models = esp_srmodel_init(kSrModelPartitionLabel);
  if (impl_->models == nullptr ||
      esp_srmodel_exists(impl_->models, const_cast<char*>(kWakeWordModelName)) < 0) {
    destroyEspSr(*impl_);
    return false;
  }

  impl_->afeConfig = afe_config_init("M", impl_->models, AFE_TYPE_SR, AFE_MODE_HIGH_PERF);
  if (impl_->afeConfig == nullptr) {
    destroyEspSr(*impl_);
    return false;
  }

  impl_->afeConfig->wakenet_init = true;
  impl_->afeConfig->wakenet_model_name = const_cast<char*>(kWakeWordModelName);
  impl_->afeConfig->wakenet_mode = DET_MODE_90;
  impl_->afeConfig->afe_perferred_core = 1;
  impl_->afeConfig->afe_perferred_priority = 3;
  impl_->afeConfig = afe_config_check(impl_->afeConfig);
  if (impl_->afeConfig == nullptr) {
    destroyEspSr(*impl_);
    return false;
  }

  impl_->afeInterface = esp_afe_handle_from_config(impl_->afeConfig);
  if (impl_->afeInterface == nullptr || impl_->afeInterface->create_from_config == nullptr) {
    destroyEspSr(*impl_);
    return false;
  }

  impl_->afeData = impl_->afeInterface->create_from_config(impl_->afeConfig);
  if (impl_->afeData == nullptr) {
    destroyEspSr(*impl_);
    return false;
  }

  if (impl_->afeInterface->set_wakenet_threshold != nullptr) {
    impl_->afeInterface->set_wakenet_threshold(impl_->afeData, 1, kWakeNetThreshold);
  }

  const int feedChunkSize =
      impl_->afeInterface->get_feed_chunksize != nullptr
          ? impl_->afeInterface->get_feed_chunksize(impl_->afeData)
          : 0;
  int feedChannels = 1;
  if (impl_->afeInterface->get_feed_channel_num != nullptr) {
    feedChannels = impl_->afeInterface->get_feed_channel_num(impl_->afeData);
  } else if (impl_->afeInterface->get_channel_num != nullptr) {
    feedChannels = impl_->afeInterface->get_channel_num(impl_->afeData);
  }
  if (feedChunkSize > 0 && feedChannels > 0) {
    impl_->requiredSamplesPerFeed = static_cast<size_t>(feedChunkSize) *
                                    static_cast<size_t>(feedChannels);
  }
  if (impl_->afeInterface->get_samp_rate != nullptr) {
    const int rate = impl_->afeInterface->get_samp_rate(impl_->afeData);
    if (rate > 0) {
      impl_->sampleRate = static_cast<uint32_t>(rate);
    }
  }
  impl_->usingEspSr = true;
#endif

  impl_->begun = true;
  return true;
}

bool EspSrFrontend::feed(const int16_t* samples, size_t sampleCount) {
  if (!impl_->begun || samples == nullptr || sampleCount == 0) {
    return false;
  }

  impl_->wakeWordHit = false;
  impl_->wakeWordIndex = 0;
  impl_->bufferedSamples.insert(impl_->bufferedSamples.end(), samples, samples + sampleCount);

#if APP_HAS_ESP_SR
  if (impl_->usingEspSr) {
    const size_t feedSamples = std::max<size_t>(1, impl_->requiredSamplesPerFeed);
    while (impl_->bufferedSamples.size() >= feedSamples) {
      if (impl_->afeInterface->feed == nullptr ||
          impl_->afeInterface->feed(impl_->afeData, impl_->bufferedSamples.data()) <= 0) {
        return false;
      }

      if (impl_->afeInterface->fetch_with_delay != nullptr) {
        afe_fetch_result_t* result = impl_->afeInterface->fetch_with_delay(impl_->afeData, 0);
        if (result != nullptr) {
          impl_->wakeWordHit = result->wakeup_state == WAKENET_DETECTED;
          impl_->wakeWordIndex = result->wake_word_index;
          impl_->voiceActive = result->vad_state == VAD_SPEECH;
          impl_->dataVolumeDb = result->data_volume;
          impl_->fetchRetValue = result->ret_value;
        }
      }

      impl_->bufferedSamples.erase(impl_->bufferedSamples.begin(),
                                   impl_->bufferedSamples.begin() + static_cast<long long>(feedSamples));
    }
    return true;
  }
#endif

  impl_->voiceActive =
      std::any_of(samples, samples + sampleCount, [](int16_t sample) { return std::abs(sample) > 64; });
  impl_->bufferedSamples.clear();
  return true;
}

bool EspSrFrontend::wakeWordHit() const {
  return impl_->wakeWordHit;
}

bool EspSrFrontend::voiceActive() const {
  return impl_->voiceActive;
}

size_t EspSrFrontend::requiredSamplesPerFeed() const {
  return impl_->requiredSamplesPerFeed;
}

uint32_t EspSrFrontend::sampleRate() const {
  return impl_->sampleRate;
}

int EspSrFrontend::wakeWordIndex() const {
  return impl_->wakeWordIndex;
}

float EspSrFrontend::dataVolumeDb() const {
  return impl_->dataVolumeDb;
}

int EspSrFrontend::fetchRetValue() const {
  return impl_->fetchRetValue;
}

}  // namespace app
