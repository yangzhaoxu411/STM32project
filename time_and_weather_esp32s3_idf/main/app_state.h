#pragma once

#include "app_types.h"

namespace app {

RuntimeState makeDefaultState();
bool isDeviceDataStale(const RuntimeState& state, uint32_t nowMs);
AlarmSnapshot buildAlarmSnapshot(const RuntimeState& state, uint32_t nowMs);

}  // namespace app
