#include "../../main/doubao_chat_text_policy.h"

#include <cassert>

int main() {
  String accumulated;

  app::appendChatTextFragment(accumulated, "今天天气");
  assert(accumulated == "今天天气");

  app::appendChatTextFragment(accumulated, "今天天气怎么样");
  assert(accumulated == "今天天气怎么样");

  app::appendChatTextFragment(accumulated, "？");
  assert(accumulated == "今天天气怎么样？");

  app::appendChatTextFragment(accumulated, "？");
  assert(accumulated == "今天天气怎么样？");

  assert(!app::shouldUseLocalChatTtsFallback("", 0));
  assert(!app::shouldUseLocalChatTtsFallback("。", 0));
  assert(app::shouldUseLocalChatTtsFallback("今天天气怎么样？", 0));
  assert(!app::shouldUseLocalChatTtsFallback("今天天气怎么样？", 1));

  return 0;
}
