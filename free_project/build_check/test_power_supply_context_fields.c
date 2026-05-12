#include "power_supply.h"

int main(void)
{
  PowerSupplyContext_t ctx = {0};

  ctx.current_limit_a = 6.0f;
  ctx.measured_voltage_raw_v = 0.0f;
  ctx.measured_current_raw_a = 0.0f;
  ctx.voltage_calibration_gain = 1.0f;
  ctx.voltage_calibration_offset_v = 0.0f;
  ctx.current_calibration_gain = 1.0f;
  ctx.current_calibration_offset_a = 0.0f;
  ctx.cv_map_gain = 0.1f;
  ctx.cv_map_offset_v = 3.0f;
  ctx.cv_mapped_dac_v = 3.0f;
  ctx.cc_pid_trim_v = 0.0f;

  return (ctx.current_limit_a > 0.0f) ? 0 : 1;
}
