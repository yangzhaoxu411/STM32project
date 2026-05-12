#include "app_state.h"

#include <stdlib.h>

namespace app {

namespace {

bool parseMetric(const String& text, float& value) {
  if (text.isEmpty()) return false;
  char* endPtr = nullptr;
  value = strtof(text.c_str(), &endPtr);
  return endPtr != text.c_str() && endPtr != nullptr && *endPtr == '\0';
}

AlarmMetricState buildMetric(const String& text, float threshold, bool allowActive) {
  AlarmMetricState metric;
  metric.enabled = threshold > 0.0f;
  metric.threshold = threshold;
  if (!metric.enabled || !allowActive) return metric;

  float parsed = 0.0f;
  if (!parseMetric(text, parsed)) return metric;

  metric.valid = true;
  metric.value = parsed;
  metric.active = parsed >= threshold;
  return metric;
}

}  // namespace

RuntimeState makeDefaultState() {
  return RuntimeState{};
}

bool isDeviceDataStale(const RuntimeState& state, uint32_t nowMs) {
  if (!state.device.valid || state.device.lastUpdateMs == 0) {
    return false;
  }
  return nowMs - state.device.lastUpdateMs > state.settings.deviceTimeoutMs;
}

AlarmSnapshot buildAlarmSnapshot(const RuntimeState& state, uint32_t nowMs) {
  AlarmSnapshot snapshot;
  const bool deviceStale = isDeviceDataStale(state, nowMs);
  const bool allowActive = state.device.valid && !deviceStale;

  snapshot.loadTemp = buildMetric(state.device.loadTemp, state.settings.loadTempAlarm, allowActive);
  snapshot.loadPower = buildMetric(state.device.loadPower, state.settings.loadPowerAlarm, allowActive);
  snapshot.psuVoltage = buildMetric(state.device.psuVoltage, state.settings.psuVoltageAlarm, allowActive);
  snapshot.psuCurrent = buildMetric(state.device.psuCurrent, state.settings.psuCurrentAlarm, allowActive);

  const AlarmMetricState metrics[] = {
      snapshot.loadTemp,
      snapshot.loadPower,
      snapshot.psuVoltage,
      snapshot.psuCurrent,
  };
  const char* labels[] = {
      "load_temp",
      "load_power",
      "psu_voltage",
      "psu_current",
  };

  for (uint8_t i = 0; i < 4; ++i) {
    if (!metrics[i].active) continue;
    snapshot.active = true;
    snapshot.count++;
    if (!snapshot.summary.isEmpty()) {
      snapshot.summary += ",";
    }
    snapshot.summary += labels[i];
  }

  if (!snapshot.active) {
    snapshot.summary = deviceStale ? "stale" : "normal";
  }
  return snapshot;
}

}  // namespace app
