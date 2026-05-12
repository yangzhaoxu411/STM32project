#include "../../main/doubao_timeout_policy.h"

#include <cassert>

int main() {
  assert(app::webSocketReadTimeoutMs(false, 12000, 200) == 12000);
  assert(app::webSocketReadTimeoutMs(true, 12000, 200) == 200);
  return 0;
}
