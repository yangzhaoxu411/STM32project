/* Includes ------------------------------------------------------------------*/
#include "electronic_load.h"
#include "eload_console.h"

#include "FreeRTOS.h"
#include "adc.h"
#include "main.h"
#include "task.h"
#include "tim.h"

#include <math.h>

#define ELECTRONIC_LOAD_MCU_ADC_REF_V        3.3f
#define ELECTRONIC_LOAD_MCU_ADC_FULL_SCALE   4095.0f
#define ELECTRONIC_LOAD_FAN_PWM_CHANNEL      TIM_CHANNEL_1
#define ELECTRONIC_LOAD_MIN_LOOP_VOLTAGE_V   0.1f

volatile ElectronicLoadContext_t g_electronic_load = {0};

static ADS1115_Handle_t s_eload_ads1115;
static MCP4725_Handle_t s_eload_mcp4725;
static TaskHandle_t s_eload_task_handle = NULL;

static ElectronicLoadContext_t *ElectronicLoad_GetContext(void)
{
  return (ElectronicLoadContext_t *)&g_electronic_load;
}

static uint32_t ElectronicLoad_GetPeriodMs(const ElectronicLoadContext_t *ctx)
{
  return (ctx->control_period_ms == 0U) ? 1U : ctx->control_period_ms;
}

static uint32_t ElectronicLoad_GetTimeoutMs(const ElectronicLoadContext_t *ctx)
{
  return (ctx->adc_timeout_ms == 0U) ? 1U : ctx->adc_timeout_ms;
}

static void ElectronicLoad_SetEnablePin(uint8_t enable)
{
  HAL_GPIO_WritePin(SYS_EN_GPIO_Port, SYS_EN_Pin, enable ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

static void ElectronicLoad_LoadDefaults(ElectronicLoadContext_t *ctx)
{
  ctx->output_enable_request = 0U;
  ctx->control_enable = 1U;
  ctx->manual_dac_override = 0U;
  ctx->measurement_valid = 0U;
  ctx->resistance_measurement_valid = 0U;
  ctx->filtered_resistance_valid = 0U;
  ctx->cr_deadband_active = 0U;
  ctx->protection_enable = 1U;
  ctx->fault_latched = 0U;
  ctx->clear_fault_request = 0U;
  ctx->fan_auto_enable = 1U;
  ctx->requested_mode = ELECTRONIC_LOAD_MODE_CC;
  ctx->active_mode = ELECTRONIC_LOAD_MODE_CC;
  ctx->fault_code = ELECTRONIC_LOAD_FAULT_NONE;
  ctx->last_hal_status = HAL_OK;
  ctx->loop_counter = 0U;
  ctx->adc_ready_irq_count = 0U;
  ctx->adc_timeout_count = 0U;
  ctx->i2c_error_count = 0U;
  ctx->fault_latch_count = 0U;
  ctx->ocp_trip_count = 0U;
  ctx->ovp_trip_count = 0U;
  ctx->otp_trip_count = 0U;
  ctx->console_rx_overflow_count = 0U;
  ctx->fan_pulse_count = 0U;
  ctx->fan_rpm = 0U;
  ctx->fan_pulses_per_revolution = 2U;
  ctx->fan_sample_period_ms = 500U;
  ctx->fan_sample_elapsed_ms = 0U;
  ctx->consecutive_adc_failures = 0U;
  ctx->consecutive_i2c_failures = 0U;
  ctx->control_period_ms = 10U;
  ctx->adc_timeout_ms = 10U;
  ctx->adc_fail_limit = 3U;
  ctx->i2c_fail_limit = 3U;
  ctx->target_current_a = 1.0f;
  ctx->target_power_w = 10.0f;
  ctx->target_resistance_ohm = 10.0f;
  ctx->commanded_current_a = 0.0f;
  ctx->measured_current_raw_a = 0.0f;
  ctx->measured_current_a = 0.0f;
  ctx->measured_voltage_raw_v = 0.0f;
  ctx->measured_voltage_v = 0.0f;
  ctx->measured_power_w = 0.0f;
  ctx->measured_resistance_raw_ohm = 0.0f;
  ctx->measured_resistance_ohm = 0.0f;
  ctx->filtered_resistance_ohm = 0.0f;
  ctx->measured_temp_c = 25.0f;
  ctx->sensed_current_input_v = 0.0f;
  ctx->sensed_voltage_input_v = 0.0f;
  ctx->ntc_pullup_ohm = 10000.0f;
  ctx->ntc_nominal_ohm = 10000.0f;
  ctx->ntc_beta = 3950.0f;
  ctx->ntc_nominal_temp_c = 25.0f;
  ctx->current_shunt_ohm = 0.003f;
  ctx->current_amplifier_gain = 50.0f;
  ctx->current_calibration_gain = 0.971f;
  ctx->current_calibration_offset_a = -0.0097f;
  ctx->voltage_divider_ratio = 21.15f;
  ctx->voltage_calibration_gain = 1.00018f;
  ctx->voltage_calibration_offset_v = 0.0f;
  ctx->resistance_measurement_min_current_a = 0.05f;
  ctx->cr_resistance_filter_alpha = 0.20f;
  ctx->cr_resistance_deadband_ohm = 0.03f;
  ctx->cr_pid_trim_limit_a = 0.10f;
  ctx->cp_pid_trim_limit_a = 0.05f;
  ctx->current_command_min_a = 0.0f;
  ctx->current_command_max_a = 5.0f;
  ctx->current_setpoint_gain_v_per_a = 0.1534f;
  ctx->current_setpoint_offset_v = 0.0525f;
  ctx->dac_min_voltage_v = 0.0f;
  ctx->dac_max_voltage_v = 5.0f;
  ctx->dac_safe_voltage_v = 0.0f;
  ctx->dac_command_voltage_v = 0.0f;
  ctx->load_command_voltage_v = 0.0f;
  ctx->cr_feedforward_current_a = 0.0f;
  ctx->cp_feedforward_current_a = 0.0f;
  ctx->cr_pid_trim_current_a = 0.0f;
  ctx->cp_pid_trim_current_a = 0.0f;
  ctx->manual_dac_voltage_v = 0.0f;
  ctx->over_current_trip_a = 0.0f;
  ctx->over_voltage_trip_v = 0.0f;
  ctx->over_temp_trip_c = 90.0f;
  ctx->fan_manual_duty_pct = 35.0f;
  ctx->fan_current_duty_pct = 35.0f;
  ctx->fan_min_duty_pct = 30.0f;
  ctx->fan_max_duty_pct = 100.0f;
  ctx->fan_temp_min_c = 40.0f;
  ctx->fan_temp_max_c = 70.0f;
  ctx->last_trip_voltage_v = 0.0f;
  ctx->last_trip_current_a = 0.0f;
  ctx->last_trip_temp_c = 0.0f;
  ctx->dac_code = 0U;
  ctx->raw_temp_adc = 0U;
  ctx->raw_current_code = 0;
  ctx->raw_voltage_code = 0;

  ctx->cr_pid.params.kp = 0.0005f;
  ctx->cr_pid.params.ki = 0.0f;
  ctx->cr_pid.params.kd = 0.0f;
  ctx->cr_pid.params.dt_s = 0.010f;
  ctx->cr_pid.params.output_min = -ctx->current_command_max_a;
  ctx->cr_pid.params.output_max = ctx->current_command_max_a;
  ctx->cr_pid.params.integral_min = -ctx->current_command_max_a;
  ctx->cr_pid.params.integral_max = ctx->current_command_max_a;
  ctx->cr_pid.params.derivative_filter_alpha = 1.0f;
  ctx->cr_pid.params.direction = PID_DIRECTION_REVERSE;

  ctx->cp_pid.params.kp = 0.0005f;
  ctx->cp_pid.params.ki = 0.0f;
  ctx->cp_pid.params.kd = 0.0f;
  ctx->cp_pid.params.dt_s = 0.010f;
  ctx->cp_pid.params.output_min = -ctx->current_command_max_a;
  ctx->cp_pid.params.output_max = ctx->current_command_max_a;
  ctx->cp_pid.params.integral_min = -ctx->current_command_max_a;
  ctx->cp_pid.params.integral_max = ctx->current_command_max_a;
  ctx->cp_pid.params.derivative_filter_alpha = 1.0f;
  ctx->cp_pid.params.direction = PID_DIRECTION_DIRECT;

  PID_Reset(&ctx->cr_pid, 0.0f, 0.0f);
  PID_Reset(&ctx->cp_pid, 0.0f, 0.0f);
}

static void ElectronicLoad_UpdateOuterLoopLimits(ElectronicLoadContext_t *ctx)
{
  float period_s = (float)ElectronicLoad_GetPeriodMs(ctx) / 1000.0f;

  ctx->cr_pid.params.dt_s = period_s;
  ctx->cp_pid.params.dt_s = period_s;
}

static float ElectronicLoad_ApplyLowPass(float previous_value, float sample_value, float alpha)
{
  float bounded_alpha = PID_Clamp(alpha, 0.0f, 1.0f);

  return previous_value + (bounded_alpha * (sample_value - previous_value));
}

static float ElectronicLoad_GetTrimLimit(float feedforward_current_a, float configured_limit_a)
{
  float proportional_limit = fabsf(feedforward_current_a) * 0.10f;
  float trim_limit = configured_limit_a;

  if (trim_limit <= 0.0f)
  {
    trim_limit = 0.0f;
  }

  if (proportional_limit > 0.02f)
  {
    if ((trim_limit <= 0.0f) || (proportional_limit < trim_limit))
    {
      trim_limit = proportional_limit;
    }
  }

  return trim_limit;
}

static void ElectronicLoad_SetPidTrimWindow(PID_Controller_t *pid, float trim_limit_a)
{
  float bounded_limit = PID_Clamp(trim_limit_a, 0.0f, 1000.0f);

  if (pid == NULL)
  {
    return;
  }

  pid->params.output_min = -bounded_limit;
  pid->params.output_max = bounded_limit;
  pid->params.integral_min = -bounded_limit;
  pid->params.integral_max = bounded_limit;
}

static void ElectronicLoad_ResetControllers(ElectronicLoadContext_t *ctx)
{
  PID_Reset(&ctx->cr_pid, 0.0f, ctx->measured_resistance_ohm);
  PID_Reset(&ctx->cp_pid, 0.0f, ctx->measured_power_w);
  ctx->commanded_current_a = 0.0f;
  ctx->load_command_voltage_v = ctx->dac_safe_voltage_v;
  ctx->cr_feedforward_current_a = 0.0f;
  ctx->cp_feedforward_current_a = 0.0f;
  ctx->cr_pid_trim_current_a = 0.0f;
  ctx->cp_pid_trim_current_a = 0.0f;
  ctx->cr_deadband_active = 0U;
  ctx->filtered_resistance_valid = 0U;
}

static void ElectronicLoad_SetFanDuty(ElectronicLoadContext_t *ctx, float duty_pct)
{
  uint32_t compare_value;
  uint32_t period_counts;

  duty_pct = PID_Clamp(duty_pct, 0.0f, 100.0f);
  ctx->fan_current_duty_pct = duty_pct;

  period_counts = __HAL_TIM_GET_AUTORELOAD(&htim3) + 1U;
  compare_value = (uint32_t)((duty_pct * (float)period_counts) / 100.0f);
  if (compare_value >= period_counts)
  {
    compare_value = period_counts - 1U;
  }

  __HAL_TIM_SET_COMPARE(&htim3, ELECTRONIC_LOAD_FAN_PWM_CHANNEL, compare_value);
}

static void ElectronicLoad_UpdateFanRpm(ElectronicLoadContext_t *ctx, uint32_t elapsed_ms)
{
  uint32_t pulse_count;

  ctx->fan_sample_elapsed_ms += elapsed_ms;
  if (ctx->fan_sample_elapsed_ms < ((ctx->fan_sample_period_ms == 0U) ? 1U : ctx->fan_sample_period_ms))
  {
    return;
  }

  pulse_count = ctx->fan_pulse_count;
  ctx->fan_pulse_count = 0U;

  if ((ctx->fan_pulses_per_revolution == 0U) || (ctx->fan_sample_elapsed_ms == 0U))
  {
    ctx->fan_rpm = 0U;
  }
  else
  {
    ctx->fan_rpm = (uint32_t)((pulse_count * 60000U) /
                              (ctx->fan_pulses_per_revolution * ctx->fan_sample_elapsed_ms));
  }

  ctx->fan_sample_elapsed_ms = 0U;
}

static void ElectronicLoad_UpdateFanControl(ElectronicLoadContext_t *ctx, uint32_t elapsed_ms)
{
  float duty_pct = ctx->fan_manual_duty_pct;

  ElectronicLoad_UpdateFanRpm(ctx, elapsed_ms);

  if (ctx->fault_latched != 0U)
  {
    duty_pct = 100.0f;
  }
  else if (ctx->fan_auto_enable != 0U)
  {
    if (ctx->measured_temp_c <= ctx->fan_temp_min_c)
    {
      duty_pct = ctx->fan_min_duty_pct;
    }
    else if (ctx->measured_temp_c >= ctx->fan_temp_max_c)
    {
      duty_pct = ctx->fan_max_duty_pct;
    }
    else if (ctx->fan_temp_max_c > ctx->fan_temp_min_c)
    {
      duty_pct = ctx->fan_min_duty_pct +
                 ((ctx->measured_temp_c - ctx->fan_temp_min_c) *
                  (ctx->fan_max_duty_pct - ctx->fan_min_duty_pct) /
                  (ctx->fan_temp_max_c - ctx->fan_temp_min_c));
    }
    else
    {
      duty_pct = ctx->fan_max_duty_pct;
    }
  }

  duty_pct = PID_Clamp(duty_pct, ctx->fan_min_duty_pct, ctx->fan_max_duty_pct);
  ElectronicLoad_SetFanDuty(ctx, duty_pct);
}

static HAL_StatusTypeDef ElectronicLoad_SetDacVoltage(ElectronicLoadContext_t *ctx, float dac_voltage)
{
  HAL_StatusTypeDef status;

  dac_voltage = PID_Clamp(dac_voltage, ctx->dac_min_voltage_v, ctx->dac_max_voltage_v);
  status = MCP4725_SetVoltage(&s_eload_mcp4725, dac_voltage, &ctx->dac_code);
  ctx->dac_command_voltage_v = dac_voltage;
  ctx->last_hal_status = (uint32_t)status;

  if (status != HAL_OK)
  {
    ctx->i2c_error_count++;
  }

  return status;
}

static float ElectronicLoad_CurrentToDacVoltage(const ElectronicLoadContext_t *ctx, float current_a)
{
  float clamped_current = PID_Clamp(current_a, ctx->current_command_min_a, ctx->current_command_max_a);
  float dac_voltage = ctx->current_setpoint_offset_v + (ctx->current_setpoint_gain_v_per_a * clamped_current);

  return PID_Clamp(dac_voltage, ctx->dac_min_voltage_v, ctx->dac_max_voltage_v);
}

static void ElectronicLoad_ApplySafeDac(ElectronicLoadContext_t *ctx)
{
  (void)ElectronicLoad_SetDacVoltage(ctx, ctx->dac_safe_voltage_v);
}

static void ElectronicLoad_UpdateEnableOutput(const ElectronicLoadContext_t *ctx)
{
  uint8_t enable = ((ctx->output_enable_request != 0U) && (ctx->fault_latched == 0U)) ? 1U : 0U;

  ElectronicLoad_SetEnablePin(enable);
}

static void ElectronicLoad_ApplySafeOutputs(ElectronicLoadContext_t *ctx)
{
  ElectronicLoad_ApplySafeDac(ctx);
  ElectronicLoad_SetEnablePin(0U);
}

static void ElectronicLoad_LatchFault(ElectronicLoadContext_t *ctx, ElectronicLoadFault_t fault_code)
{
  if (ctx->fault_latched == 0U)
  {
    ctx->fault_latch_count++;
  }

  ctx->fault_latched = 1U;
  ctx->fault_code = fault_code;
  ctx->last_trip_current_a = ctx->measured_current_a;
  ctx->last_trip_voltage_v = ctx->measured_voltage_v;
  ctx->last_trip_temp_c = ctx->measured_temp_c;

  if (fault_code == ELECTRONIC_LOAD_FAULT_OCP)
  {
    ctx->ocp_trip_count++;
  }
  else if (fault_code == ELECTRONIC_LOAD_FAULT_OVP)
  {
    ctx->ovp_trip_count++;
  }
  else if (fault_code == ELECTRONIC_LOAD_FAULT_OTP)
  {
    ctx->otp_trip_count++;
  }

  ElectronicLoad_ApplySafeOutputs(ctx);
  ElectronicLoad_ResetControllers(ctx);
}

static void ElectronicLoad_ClearFault(ElectronicLoadContext_t *ctx)
{
  ctx->fault_latched = 0U;
  ctx->fault_code = ELECTRONIC_LOAD_FAULT_NONE;
  ctx->clear_fault_request = 0U;
  ctx->consecutive_adc_failures = 0U;
  ctx->consecutive_i2c_failures = 0U;
  ctx->output_enable_request = 0U;
  ElectronicLoad_ApplySafeOutputs(ctx);
  ElectronicLoad_ResetControllers(ctx);
}

static void ElectronicLoad_RegisterAdcTimeout(ElectronicLoadContext_t *ctx)
{
  ctx->consecutive_adc_failures++;

  if (ctx->consecutive_adc_failures >= ((ctx->adc_fail_limit == 0U) ? 1U : ctx->adc_fail_limit))
  {
    ElectronicLoad_LatchFault(ctx, ELECTRONIC_LOAD_FAULT_ADC_TIMEOUT);
  }
  else
  {
    ElectronicLoad_ApplySafeDac(ctx);
    ElectronicLoad_UpdateEnableOutput(ctx);
    ElectronicLoad_ResetControllers(ctx);
  }
}

static void ElectronicLoad_RegisterI2CFault(ElectronicLoadContext_t *ctx)
{
  ctx->consecutive_i2c_failures++;

  if (ctx->consecutive_i2c_failures >= ((ctx->i2c_fail_limit == 0U) ? 1U : ctx->i2c_fail_limit))
  {
    ElectronicLoad_LatchFault(ctx, ELECTRONIC_LOAD_FAULT_I2C);
  }
  else
  {
    ElectronicLoad_ApplySafeDac(ctx);
    ElectronicLoad_UpdateEnableOutput(ctx);
    ElectronicLoad_ResetControllers(ctx);
  }
}

static HAL_StatusTypeDef ElectronicLoad_SampleExternalChannel(ElectronicLoadContext_t *ctx,
                                                              ADS1115_Channel_t channel,
                                                              int16_t *raw_code,
                                                              float *input_voltage)
{
  HAL_StatusTypeDef status;
  TickType_t timeout_ticks;

  while (ulTaskNotifyTake(pdTRUE, 0U) != 0U)
  {
    /* Drain stale notifications before starting a new conversion. */
  }

  status = ADS1115_StartSingleEnded(&s_eload_ads1115, channel);
  if (status != HAL_OK)
  {
    ctx->last_hal_status = (uint32_t)status;
    ctx->i2c_error_count++;
    return status;
  }

  timeout_ticks = pdMS_TO_TICKS(ElectronicLoad_GetTimeoutMs(ctx));
  if (timeout_ticks == 0U)
  {
    timeout_ticks = 1U;
  }

  if (ulTaskNotifyTake(pdTRUE, timeout_ticks) == 0U)
  {
    status = ADS1115_WaitConversionReady(&s_eload_ads1115, ElectronicLoad_GetTimeoutMs(ctx));
    if (status != HAL_OK)
    {
      if (status == HAL_TIMEOUT)
      {
        ctx->adc_timeout_count++;
      }
      else
      {
        ctx->i2c_error_count++;
      }

      ctx->last_hal_status = (uint32_t)status;
      return status;
    }
  }

  status = ADS1115_ReadRaw(&s_eload_ads1115, raw_code);
  if (status != HAL_OK)
  {
    ctx->last_hal_status = (uint32_t)status;
    ctx->i2c_error_count++;
    return status;
  }

  *input_voltage = ADS1115_RawToVoltage(&s_eload_ads1115, *raw_code);
  if (*input_voltage < 0.0f)
  {
    *input_voltage = 0.0f;
  }

  return HAL_OK;
}

static float ElectronicLoad_ConvertTemperatureC(const ElectronicLoadContext_t *ctx, uint16_t raw_adc)
{
  float measured_voltage;
  float resistance_ohm;
  float nominal_kelvin;
  float temperature_kelvin;

  if ((ctx->ntc_pullup_ohm <= 0.0f) || (ctx->ntc_nominal_ohm <= 0.0f) || (ctx->ntc_beta <= 0.0f))
  {
    return 0.0f;
  }

  measured_voltage = ((float)raw_adc / ELECTRONIC_LOAD_MCU_ADC_FULL_SCALE) * ELECTRONIC_LOAD_MCU_ADC_REF_V;
  measured_voltage = PID_Clamp(measured_voltage, 0.001f, ELECTRONIC_LOAD_MCU_ADC_REF_V - 0.001f);
  resistance_ohm = ctx->ntc_pullup_ohm * measured_voltage /
                   (ELECTRONIC_LOAD_MCU_ADC_REF_V - measured_voltage);

  nominal_kelvin = ctx->ntc_nominal_temp_c + 273.15f;
  temperature_kelvin = 1.0f /
                       ((1.0f / nominal_kelvin) +
                        (logf(resistance_ohm / ctx->ntc_nominal_ohm) / ctx->ntc_beta));

  return temperature_kelvin - 273.15f;
}

static HAL_StatusTypeDef ElectronicLoad_SampleTemperature(ElectronicLoadContext_t *ctx)
{
  HAL_StatusTypeDef status;

  status = HAL_ADC_Start(&hadc1);
  if (status != HAL_OK)
  {
    ctx->last_hal_status = (uint32_t)status;
    return status;
  }

  status = HAL_ADC_PollForConversion(&hadc1, 10U);
  if (status == HAL_OK)
  {
    ctx->raw_temp_adc = (uint16_t)HAL_ADC_GetValue(&hadc1);
    ctx->measured_temp_c = ElectronicLoad_ConvertTemperatureC(ctx, ctx->raw_temp_adc);
  }

  (void)HAL_ADC_Stop(&hadc1);
  ctx->last_hal_status = (uint32_t)status;
  return status;
}

static HAL_StatusTypeDef ElectronicLoad_SampleMeasurements(ElectronicLoadContext_t *ctx)
{
  HAL_StatusTypeDef status;

  status = ElectronicLoad_SampleExternalChannel(ctx,
                                                ADS1115_CHANNEL_2,
                                                &ctx->raw_current_code,
                                                &ctx->sensed_current_input_v);
  if (status != HAL_OK)
  {
    return status;
  }

  status = ElectronicLoad_SampleExternalChannel(ctx,
                                                ADS1115_CHANNEL_3,
                                                &ctx->raw_voltage_code,
                                                &ctx->sensed_voltage_input_v);
  if (status != HAL_OK)
  {
    return status;
  }

  if ((ctx->current_shunt_ohm > 0.0f) && (ctx->current_amplifier_gain > 0.0f))
  {
    ctx->measured_current_raw_a = ctx->sensed_current_input_v /
                                  (ctx->current_shunt_ohm * ctx->current_amplifier_gain);
  }
  else
  {
    ctx->measured_current_raw_a = 0.0f;
  }

  ctx->measured_current_a = (ctx->measured_current_raw_a * ctx->current_calibration_gain) +
                            ctx->current_calibration_offset_a;

  ctx->measured_voltage_raw_v = ctx->sensed_voltage_input_v * ctx->voltage_divider_ratio;
  ctx->measured_voltage_v = (ctx->measured_voltage_raw_v * ctx->voltage_calibration_gain) +
                            ctx->voltage_calibration_offset_v;
  if (ctx->measured_voltage_v < 0.0f)
  {
    ctx->measured_voltage_v = 0.0f;
  }
  ctx->measured_power_w = ctx->measured_voltage_v * ctx->measured_current_a;
  if (fabsf(ctx->measured_current_a) >= ctx->resistance_measurement_min_current_a)
  {
    ctx->measured_resistance_raw_ohm = ctx->measured_voltage_v / ctx->measured_current_a;
    if (ctx->filtered_resistance_valid == 0U)
    {
      ctx->filtered_resistance_ohm = ctx->measured_resistance_raw_ohm;
      ctx->filtered_resistance_valid = 1U;
    }
    else
    {
      ctx->filtered_resistance_ohm = ElectronicLoad_ApplyLowPass(ctx->filtered_resistance_ohm,
                                                                 ctx->measured_resistance_raw_ohm,
                                                                 ctx->cr_resistance_filter_alpha);
    }
    ctx->measured_resistance_ohm = ctx->filtered_resistance_ohm;
    ctx->resistance_measurement_valid = 1U;
  }
  else
  {
    ctx->measured_resistance_raw_ohm = 0.0f;
    ctx->resistance_measurement_valid = 0U;
    ctx->filtered_resistance_valid = 0U;
    ctx->cr_deadband_active = 0U;
  }
  ctx->measurement_valid = 1U;
  ctx->consecutive_adc_failures = 0U;
  return HAL_OK;
}

static ElectronicLoadFault_t ElectronicLoad_CheckProtections(const ElectronicLoadContext_t *ctx)
{
  if ((ctx->protection_enable == 0U) || (ctx->measurement_valid == 0U))
  {
    return ELECTRONIC_LOAD_FAULT_NONE;
  }

  if ((ctx->over_temp_trip_c > 0.0f) && (ctx->measured_temp_c >= ctx->over_temp_trip_c))
  {
    return ELECTRONIC_LOAD_FAULT_OTP;
  }

  if ((ctx->over_voltage_trip_v > 0.0f) && (ctx->measured_voltage_v >= ctx->over_voltage_trip_v))
  {
    return ELECTRONIC_LOAD_FAULT_OVP;
  }

  if ((ctx->over_current_trip_a > 0.0f) && (ctx->measured_current_a >= ctx->over_current_trip_a))
  {
    return ELECTRONIC_LOAD_FAULT_OCP;
  }

  return ELECTRONIC_LOAD_FAULT_NONE;
}

static void ElectronicLoad_ControlStep(ElectronicLoadContext_t *ctx)
{
  float desired_current_a = 0.0f;
  float command_voltage = ctx->dac_safe_voltage_v;
  float trim_limit_a = 0.0f;

  if ((ctx->fault_latched != 0U) || (ctx->output_enable_request == 0U))
  {
    ctx->active_mode = ctx->requested_mode;
    ElectronicLoad_ApplySafeOutputs(ctx);
    ElectronicLoad_ResetControllers(ctx);
    return;
  }

  if (ctx->active_mode != ctx->requested_mode)
  {
    ElectronicLoad_ResetControllers(ctx);
  }

  ElectronicLoad_UpdateOuterLoopLimits(ctx);
  ElectronicLoad_UpdateEnableOutput(ctx);

  if (ctx->manual_dac_override != 0U)
  {
    command_voltage = PID_Clamp(ctx->manual_dac_voltage_v, ctx->dac_min_voltage_v, ctx->dac_max_voltage_v);
    ctx->commanded_current_a = 0.0f;
    ctx->load_command_voltage_v = command_voltage;
    ctx->cr_feedforward_current_a = 0.0f;
    ctx->cp_feedforward_current_a = 0.0f;
    ctx->cr_pid_trim_current_a = 0.0f;
    ctx->cp_pid_trim_current_a = 0.0f;
    PID_Reset(&ctx->cr_pid, 0.0f, ctx->measured_resistance_ohm);
    PID_Reset(&ctx->cp_pid, 0.0f, ctx->measured_power_w);
  }
  else if (ctx->control_enable == 0U)
  {
    command_voltage = PID_Clamp(ctx->manual_dac_voltage_v, ctx->dac_min_voltage_v, ctx->dac_max_voltage_v);
    ctx->commanded_current_a = 0.0f;
    ctx->load_command_voltage_v = command_voltage;
    ctx->cr_feedforward_current_a = 0.0f;
    ctx->cp_feedforward_current_a = 0.0f;
    ctx->cr_pid_trim_current_a = 0.0f;
    ctx->cp_pid_trim_current_a = 0.0f;
    PID_Reset(&ctx->cr_pid, 0.0f, ctx->measured_resistance_ohm);
    PID_Reset(&ctx->cp_pid, 0.0f, ctx->measured_power_w);
  }
  else
  {
    switch ((ElectronicLoadMode_t)ctx->requested_mode)
    {
      case ELECTRONIC_LOAD_MODE_CR:
        if ((ctx->target_resistance_ohm > 0.0f) && (ctx->measured_voltage_v > 0.0f))
        {
          ctx->cr_feedforward_current_a = ctx->measured_voltage_v / ctx->target_resistance_ohm;
          ctx->cr_pid_trim_current_a = 0.0f;
          ctx->cr_deadband_active = 0U;
          desired_current_a = ctx->cr_feedforward_current_a;
          PID_Reset(&ctx->cr_pid, 0.0f, ctx->measured_resistance_ohm);
        }
        else
        {
          ctx->cr_feedforward_current_a = 0.0f;
          ctx->cr_pid_trim_current_a = 0.0f;
          ctx->cr_deadband_active = 0U;
          desired_current_a = 0.0f;
          PID_Reset(&ctx->cr_pid, 0.0f, ctx->measured_resistance_ohm);
        }

        ctx->cp_feedforward_current_a = 0.0f;
        ctx->cp_pid_trim_current_a = 0.0f;
        PID_Reset(&ctx->cp_pid, 0.0f, ctx->measured_power_w);
        break;

      case ELECTRONIC_LOAD_MODE_CP:
        if (ctx->measured_voltage_v >= ELECTRONIC_LOAD_MIN_LOOP_VOLTAGE_V)
        {
          ctx->cr_deadband_active = 0U;
          ctx->cp_feedforward_current_a = ctx->target_power_w / ctx->measured_voltage_v;
          trim_limit_a = ElectronicLoad_GetTrimLimit(ctx->cp_feedforward_current_a, ctx->cp_pid_trim_limit_a);
          ElectronicLoad_SetPidTrimWindow(&ctx->cp_pid, trim_limit_a);
          ctx->cp_pid_trim_current_a = PID_Update(&ctx->cp_pid,
                                                  ctx->target_power_w,
                                                  ctx->measured_power_w);
          desired_current_a = ctx->cp_feedforward_current_a + ctx->cp_pid_trim_current_a;
        }
        else
        {
          ctx->cr_deadband_active = 0U;
          ctx->cp_feedforward_current_a = 0.0f;
          ctx->cp_pid_trim_current_a = 0.0f;
          desired_current_a = 0.0f;
          PID_Reset(&ctx->cp_pid, 0.0f, ctx->measured_power_w);
        }

        ctx->cr_feedforward_current_a = 0.0f;
        ctx->cr_pid_trim_current_a = 0.0f;
        PID_Reset(&ctx->cr_pid, 0.0f, ctx->measured_resistance_ohm);
        break;

      case ELECTRONIC_LOAD_MODE_CC:
      default:
        ctx->cr_deadband_active = 0U;
        desired_current_a = ctx->target_current_a;
        ctx->cr_feedforward_current_a = 0.0f;
        ctx->cp_feedforward_current_a = 0.0f;
        ctx->cr_pid_trim_current_a = 0.0f;
        ctx->cp_pid_trim_current_a = 0.0f;
        PID_Reset(&ctx->cr_pid, 0.0f, ctx->measured_resistance_ohm);
        PID_Reset(&ctx->cp_pid, 0.0f, ctx->measured_power_w);
        break;
    }

    desired_current_a = PID_Clamp(desired_current_a,
                                  ctx->current_command_min_a,
                                  ctx->current_command_max_a);
    ctx->commanded_current_a = desired_current_a;
    command_voltage = ElectronicLoad_CurrentToDacVoltage(ctx, desired_current_a);
    ctx->load_command_voltage_v = command_voltage;
  }

  ctx->active_mode = ctx->requested_mode;

  if (ElectronicLoad_SetDacVoltage(ctx, command_voltage) == HAL_OK)
  {
    ctx->consecutive_i2c_failures = 0U;
    if (ctx->fault_latched == 0U)
    {
      ctx->fault_code = ELECTRONIC_LOAD_FAULT_NONE;
    }
  }
  else
  {
    ElectronicLoad_RegisterI2CFault(ctx);
  }
}

void ElectronicLoad_Init(void)
{
  ElectronicLoadContext_t *ctx = ElectronicLoad_GetContext();

  ElectronicLoad_LoadDefaults(ctx);
  (void)ADS1115_Init(&s_eload_ads1115, &hi2c1, ADS1115_ADDRESS_GND);
  (void)MCP4725_Init(&s_eload_mcp4725, &hi2c1, MCP4725_ADDRESS_VDD, 5.0f);
  ElectronicLoad_SetEnablePin(0U);
  (void)HAL_TIM_PWM_Start(&htim3, ELECTRONIC_LOAD_FAN_PWM_CHANNEL);
  ElectronicLoad_SetFanDuty(ctx, ctx->fan_manual_duty_pct);
  ElectronicLoad_ApplySafeOutputs(ctx);
  ELoadConsole_Init();
}

void ElectronicLoad_Task(void const *argument)
{
  ElectronicLoadContext_t *ctx = ElectronicLoad_GetContext();
  TickType_t last_wake_time;
  HAL_StatusTypeDef status;
  ElectronicLoadFault_t fault;
  uint32_t period_ms;

  (void)argument;
  s_eload_task_handle = xTaskGetCurrentTaskHandle();
  last_wake_time = xTaskGetTickCount();

  for (;;)
  {
    period_ms = ElectronicLoad_GetPeriodMs(ctx);
    ctx->loop_counter++;
    ELoadConsole_Process();

    if (ctx->clear_fault_request != 0U)
    {
      ElectronicLoad_ClearFault(ctx);
    }

    (void)ElectronicLoad_SampleTemperature(ctx);

    status = ElectronicLoad_SampleMeasurements(ctx);
    if (status == HAL_OK)
    {
      ctx->consecutive_i2c_failures = 0U;
      fault = ElectronicLoad_CheckProtections(ctx);
      if (fault != ELECTRONIC_LOAD_FAULT_NONE)
      {
        ElectronicLoad_LatchFault(ctx, fault);
      }
      else
      {
        ElectronicLoad_ControlStep(ctx);
      }
    }
    else
    {
      ctx->measurement_valid = 0U;
      if (ctx->output_enable_request != 0U)
      {
        if (status == HAL_TIMEOUT)
        {
          ElectronicLoad_RegisterAdcTimeout(ctx);
        }
        else
        {
          ElectronicLoad_RegisterI2CFault(ctx);
        }
      }
      else
      {
        ElectronicLoad_ApplySafeOutputs(ctx);
        ElectronicLoad_ResetControllers(ctx);
      }
    }

    ElectronicLoad_UpdateFanControl(ctx, period_ms);
    ELoadConsole_ProcessTelemetry(period_ms);
    vTaskDelayUntil(&last_wake_time, pdMS_TO_TICKS(period_ms));
  }
}

void ElectronicLoad_NotifyGpioExti(uint16_t gpio_pin)
{
  BaseType_t higher_priority_task_woken = pdFALSE;
  ElectronicLoadContext_t *ctx = ElectronicLoad_GetContext();

  if (gpio_pin == LOAD_ADC_RDY_Pin)
  {
    ctx->adc_ready_irq_count++;
    if (s_eload_task_handle != NULL)
    {
      vTaskNotifyGiveFromISR(s_eload_task_handle, &higher_priority_task_woken);
      portYIELD_FROM_ISR(higher_priority_task_woken);
    }
  }
  else if (gpio_pin == FANSPED_Pin)
  {
    ctx->fan_pulse_count++;
  }
}
