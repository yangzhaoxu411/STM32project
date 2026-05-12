#include "../../main/doubao_socket_wait_policy.h"

#include <cassert>
#include <cstdint>

int main() {
  constexpr uint32_t kGraceMs = 1500;

  assert(app::shouldDelaySocketClose(true, false, 0, 100, kGraceMs));
  assert(app::shouldDelaySocketClose(true, false, 100, 1599, kGraceMs));
  assert(!app::shouldDelaySocketClose(true, false, 100, 1600, kGraceMs));
  assert(!app::shouldDelaySocketClose(false, false, 0, 100, kGraceMs));
  assert(!app::shouldDelaySocketClose(true, true, 0, 100, kGraceMs));

  return 0;
}
