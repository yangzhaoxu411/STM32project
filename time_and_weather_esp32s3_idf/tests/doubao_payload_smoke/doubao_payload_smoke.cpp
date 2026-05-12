#include "../../main/doubao_session.h"
#include "../../main/app_config.h"

#include <cassert>
#include <cstdint>
#include <string>

namespace {

void assertContains(const std::string& haystack, const char* needle) {
  assert(haystack.find(needle) != std::string::npos);
}

}  // namespace

int main() {
  const std::string payload = app::buildStartSessionJson().c_str();
  const std::string voicePayload =
      app::buildStartSessionJson(app::kDoubaoRealtimeInputModePushToTalk).c_str();
  assert(!payload.empty());
  assert(!voicePayload.empty());

  assertContains(payload, "\"tts\"");
  assertContains(payload, "\"speaker\":\"zh_female_vv_jupiter_bigtts\"");
  assertContains(payload, "\"audio_config\"");
  assertContains(payload, "\"format\":\"pcm_s16le\"");
  assertContains(payload, "\"sample_rate\":24000");
  assertContains(payload, "\"channel\":1");

  assertContains(payload, "\"asr\"");
  assertContains(payload, "\"audio_info\"");
  assertContains(payload, "\"format\":\"pcm\"");
  assertContains(payload, "\"sample_rate\":16000");

  assertContains(payload, "\"dialog\"");
  assertContains(payload, "\"bot_name\":\"Doubao\"");
  assertContains(payload, "\"system_role\":\"");
  assertContains(payload, "\"dialog_id\":\"\"");
  assertContains(payload, "\"extra\"");
  assertContains(payload, "\"input_mod\":\"text\"");
  assertContains(payload, "\"model\":\"1.2.1.1\"");
  assertContains(payload, "\"strict_audit\":true");
  assertContains(voicePayload, "\"input_mod\":\"push_to_talk\"");

  app::DoubaoSession session;
  assert(session.begin());
  assert(session.endpoint() == "wss://openspeech.bytedance.com/api/v3/realtime/dialogue");
  assert(session.resourceId() == "volc.speech.dialog");
  assert(session.apiKey() == "PlgvMymc7f3tQnJ6");
  assert(session.appId() == "2866741154");
  assert(session.accessKey() == "Nat4TKqsKMatOt09aRlemQw4MZvA59G6");
  assert(session.open());
  assert(session.startSession());
  assert(session.sessionPayload() == payload);
  assert(!session.sendAudioChunk(nullptr, 0));
  assert(!session.endAsr());

  static const uint8_t kAudio[] = {0x01, 0x02, 0x03, 0x04};
  assert(!session.sendAudioChunk(kAudio, 0));
  assert(!session.sendAudioChunk(kAudio, sizeof(kAudio)));
  assert(session.audioBytesSent() == 0);
  assert(!session.isAsrEnded());

  app::DoubaoSession voiceSession;
  assert(voiceSession.begin());
  assert(voiceSession.open());
  assert(voiceSession.startSession(app::kDoubaoRealtimeInputModePushToTalk));
  assert(voiceSession.sessionPayload() == voicePayload);
  assert(!voiceSession.sendAudioChunk(kAudio, sizeof(kAudio)));
  assert(!voiceSession.endAsr());
  voiceSession.markConnectionConfirmed();
  assert(!voiceSession.sendAudioChunk(kAudio, sizeof(kAudio)));
  assert(!voiceSession.endAsr());
  voiceSession.markSessionConfirmed();
  assert(!voiceSession.endAsr());
  assert(voiceSession.sendAudioChunk(kAudio, sizeof(kAudio)));
  assert(voiceSession.audioBytesSent() == sizeof(kAudio));
  assert(voiceSession.endAsr());
  assert(voiceSession.isConnectionConfirmed());
  assert(voiceSession.isSessionConfirmed());
  assert(voiceSession.isAsrEnded());
  voiceSession.close();

  session.close();

  return 0;
}
