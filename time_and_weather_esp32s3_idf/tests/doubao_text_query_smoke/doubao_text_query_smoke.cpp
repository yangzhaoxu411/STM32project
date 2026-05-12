#include "../../main/doubao_session.h"

#include <cassert>
#include <string>

int main() {
  const std::string simple = app::buildChatTextQueryJson("hello").c_str();
  assert(simple.find("\"content\":\"hello\"") != std::string::npos);

  const std::string escaped = app::buildChatTextQueryJson("he\"llo\nok").c_str();
  assert(escaped.find("\\\"") != std::string::npos);
  assert(escaped.find("\\n") != std::string::npos);

  const std::string empty = app::buildChatTextQueryJson("").c_str();
  assert(empty.find("\"content\":\"\"") != std::string::npos);

  return 0;
}
