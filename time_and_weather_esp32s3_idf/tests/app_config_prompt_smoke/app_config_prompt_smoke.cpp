#include "../../main/app_config.h"

#include <cassert>
#include <cstring>

int main() {
  assert(std::strstr(app::kDoubaoRealtimeSystemRole, "xiaosurou") != nullptr);
  assert(std::strstr(app::kDoubaoRealtimeSystemRole, "Chinese") != nullptr);
  return 0;
}
