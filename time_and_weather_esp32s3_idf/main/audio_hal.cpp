#include "audio_hal.h"
#include "voice_config.h"

#include <driver/gpio.h>

#include <esp_err.h>

namespace app {
namespace {

constexpr gpio_num_t kMicDataPin = static_cast<gpio_num_t>(kVoiceI2sMicDataPin);
constexpr gpio_num_t kBclkPin = static_cast<gpio_num_t>(kVoiceI2sBclkPin);
constexpr gpio_num_t kWsPin = static_cast<gpio_num_t>(kVoiceI2sWsPin);
constexpr gpio_num_t kSpeakerDataPin = static_cast<gpio_num_t>(kVoiceI2sAmpDataPin);
constexpr size_t kTxKeepAliveFrames = 16;
constexpr size_t kTxKeepAliveBytes = kTxKeepAliveFrames * kVoiceI2sBusFrameBytes;
constexpr size_t kTxStopSilenceFrames = 256;
constexpr size_t kTxStopSilenceBytes = kTxStopSilenceFrames * kVoiceI2sBusFrameBytes;

bool isFrameAligned(size_t bytes) {
  return (bytes % kVoiceI2sBusFrameBytes) == 0;
}

bool enableChannel(i2s_chan_handle_t handle, bool* enabled) {
  if (handle == nullptr || *enabled) {
    return true;
  }
  if (i2s_channel_enable(handle) != ESP_OK) {
    return false;
  }
  *enabled = true;
  return true;
}

bool preloadAndEnableTx(i2s_chan_handle_t handle,
                        bool* enabled,
                        const void* src,
                        size_t bytes,
                        size_t* bytesPreloaded) {
  *bytesPreloaded = 0;
  if (*enabled) {
    return true;
  }
  if (i2s_channel_preload_data(handle, src, bytes, bytesPreloaded) != ESP_OK) {
    return false;
  }
  return enableChannel(handle, enabled);
}

bool ensureTxClocking(i2s_chan_handle_t handle, bool* enabled) {
  if (handle == nullptr) {
    return false;
  }
  if (*enabled) {
    return true;
  }

  static const uint8_t kSilence[kTxKeepAliveBytes] = {};
  size_t bytesPreloaded = 0;
  return preloadAndEnableTx(handle, enabled, kSilence, sizeof(kSilence), &bytesPreloaded);
}

void disableChannel(i2s_chan_handle_t handle, bool* enabled) {
  if (handle == nullptr || !*enabled) {
    return;
  }
  if (i2s_channel_disable(handle) == ESP_OK) {
    *enabled = false;
  }
}

}  // namespace

void AudioHal::reset() {
  disableChannel(txHandle_, &txEnabled_);
  disableChannel(rxHandle_, &rxEnabled_);

  if (txHandle_ != nullptr) {
    i2s_del_channel(txHandle_);
  }
  if (rxHandle_ != nullptr && rxHandle_ != txHandle_) {
    i2s_del_channel(rxHandle_);
  }

  txHandle_ = nullptr;
  rxHandle_ = nullptr;
  txEnabled_ = false;
  rxEnabled_ = false;
  lastReadError_ = ESP_OK;
  lastReadTimedOut_ = false;
  readTimeoutCount_ = 0;
}

bool AudioHal::begin() {
  if ((txHandle_ == nullptr) != (rxHandle_ == nullptr)) {
    reset();
  }

  if (txHandle_ != nullptr && rxHandle_ != nullptr) {
    return true;
  }

  i2s_chan_config_t chanCfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_AUTO, I2S_ROLE_MASTER);
  if (i2s_new_channel(&chanCfg, &txHandle_, &rxHandle_) != ESP_OK) {
    reset();
    return false;
  }

  i2s_std_config_t stdCfg = {
      I2S_STD_CLK_DEFAULT_CONFIG(kVoiceI2sBusSampleRate),
      I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_STEREO),
      {
          I2S_GPIO_UNUSED,
          kBclkPin,
          kWsPin,
          kSpeakerDataPin,
          kMicDataPin,
          {
              false,
              false,
              false,
          },
      },
  };

  if (i2s_channel_init_std_mode(txHandle_, &stdCfg) != ESP_OK ||
      i2s_channel_init_std_mode(rxHandle_, &stdCfg) != ESP_OK) {
    reset();
    return false;
  }

  if (!ensureTxClocking(txHandle_, &txEnabled_)) {
    reset();
    return false;
  }

  if (!enableChannel(rxHandle_, &rxEnabled_)) {
    reset();
    return false;
  }

  return true;
}

size_t AudioHal::readMic(void* dst, size_t bytes, uint32_t timeoutMs) {
  if (dst == nullptr || bytes == 0 || !isFrameAligned(bytes)) {
    lastReadError_ = ESP_ERR_INVALID_ARG;
    lastReadTimedOut_ = false;
    return 0;
  }

  if (rxHandle_ == nullptr) {
    lastReadError_ = ESP_ERR_INVALID_STATE;
    lastReadTimedOut_ = false;
    return 0;
  }

  if (!enableChannel(rxHandle_, &rxEnabled_)) {
    lastReadError_ = ESP_FAIL;
    lastReadTimedOut_ = false;
    return 0;
  }
  if (!ensureTxClocking(txHandle_, &txEnabled_)) {
    lastReadError_ = ESP_FAIL;
    lastReadTimedOut_ = false;
    return 0;
  }

  size_t bytesRead = 0;
  const esp_err_t err = i2s_channel_read(rxHandle_, dst, bytes, &bytesRead, timeoutMs);
  lastReadError_ = err;
  lastReadTimedOut_ = err == ESP_ERR_TIMEOUT;
  if (lastReadTimedOut_) {
    ++readTimeoutCount_;
  }
  if (err == ESP_OK || err == ESP_ERR_TIMEOUT) {
    return bytesRead;
  }
  return 0;
}

size_t AudioHal::writeSpeaker(const void* src, size_t bytes, uint32_t timeoutMs) {
  if (src == nullptr || bytes == 0 || !isFrameAligned(bytes) || txHandle_ == nullptr) {
    return 0;
  }

  size_t bytesWritten = 0;
  size_t bytesPreloaded = 0;
  if (!preloadAndEnableTx(txHandle_, &txEnabled_, src, bytes, &bytesPreloaded)) {
    return 0;
  }
  bytesWritten += bytesPreloaded;

  if (bytesWritten == bytes) {
    return bytesWritten;
  }

  const auto* writePtr = static_cast<const uint8_t*>(src) + bytesPreloaded;
  size_t streamWritten = 0;
  const esp_err_t err =
      i2s_channel_write(txHandle_, writePtr, bytes - bytesPreloaded, &streamWritten, timeoutMs);
  if (err == ESP_OK || err == ESP_ERR_TIMEOUT) {
    return bytesWritten + streamWritten;
  }
  return 0;
}

void AudioHal::stopPlayback() {
  if (txHandle_ != nullptr && txEnabled_) {
    static const uint8_t kStopSilence[kTxStopSilenceBytes] = {};
    size_t bytesPreloaded = 0;
    size_t bytesWritten = 0;
    if (i2s_channel_preload_data(txHandle_, kStopSilence, sizeof(kStopSilence), &bytesPreloaded) == ESP_OK) {
      bytesWritten = bytesPreloaded;
    }
    if (bytesWritten < sizeof(kStopSilence)) {
      size_t streamWritten = 0;
      (void)i2s_channel_write(txHandle_,
                              kStopSilence + bytesWritten,
                              sizeof(kStopSilence) - bytesWritten,
                              &streamWritten,
                              20);
    }
  }
  disableChannel(txHandle_, &txEnabled_);
}

int32_t AudioHal::lastReadError() const {
  return lastReadError_;
}

bool AudioHal::lastReadTimedOut() const {
  return lastReadTimedOut_;
}

uint32_t AudioHal::readTimeoutCount() const {
  return readTimeoutCount_;
}

}  // namespace app
