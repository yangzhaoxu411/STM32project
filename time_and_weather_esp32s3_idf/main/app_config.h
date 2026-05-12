#pragma once

#include <stdint.h>

namespace app {
constexpr uint32_t kUartBaudRate = 115200;
constexpr int kUartTxPin = 9;
constexpr int kUartRxPin = 10;
constexpr uint16_t kHttpPort = 80;
constexpr uint16_t kPushPort = 81;
constexpr uint32_t kDefaultWeatherIntervalMs = 10UL * 60UL * 1000UL;
constexpr uint32_t kDefaultDeviceTimeoutMs = 30000UL;
constexpr uint8_t kMaxSavedWiFi = 6;
constexpr char kDefaultCity[] = "Beijing";
constexpr char kProtocolVersion[] = "3.0";
constexpr char kMdnsHost[] = "esp32-panel";

constexpr char kDoubaoRealtimeWsEndpoint[] =
    "wss://openspeech.bytedance.com/api/v3/realtime/dialogue";
constexpr char kDoubaoRealtimeResourceId[] = "volc.speech.dialog";
constexpr char kDoubaoRealtimeApiKey[] = "PlgvMymc7f3tQnJ6";
constexpr char kDoubaoRealtimeAppId[] = "2866741154";
constexpr char kDoubaoRealtimeAccessKey[] = "Nat4TKqsKMatOt09aRlemQw4MZvA59G6";
constexpr char kDoubaoRealtimeModelVersion[] = "1.2.1.1";
constexpr char kDoubaoRealtimeSpeaker[] = "zh_female_vv_jupiter_bigtts";
constexpr char kDoubaoRealtimeInputModeText[] = "text";
constexpr char kDoubaoRealtimeInputModePushToTalk[] = "push_to_talk";
constexpr char kDoubaoRealtimeInputMode[] = "text";
constexpr char kDoubaoRealtimeTtsFormat[] = "pcm_s16le";
constexpr uint32_t kDoubaoRealtimeTtsSampleRate = 24000;
constexpr uint8_t kDoubaoRealtimeTtsChannels = 1;
constexpr char kDoubaoRealtimeBotName[] = "Doubao";
constexpr char kDoubaoRealtimeSystemRole[] =
    "When the recognized transcript is only the wake word xiaosurou, "
    "reply very briefly. For any normal question, answer naturally in Chinese "
    "with useful text and audio.";
constexpr char kDoubaoRealtimeSpeakingStyle[] = "";
}  // namespace app
