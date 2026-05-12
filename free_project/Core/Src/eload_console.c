/* Includes ------------------------------------------------------------------*/
#include "eload_console.h"
#include "console_router.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ELOAD_CONSOLE_TX_BUFFER_SIZE  256U
#define ELOAD_CONSOLE_TELEMETRY_MS    100U

static uint32_t s_console_telemetry_elapsed_ms = 0U;

static void ELoadConsole_HandleCommand(char *line);

static ElectronicLoadContext_t *ELoadConsole_GetContext(void)
{
  return (ElectronicLoadContext_t *)&g_electronic_load;
}

static const char *ELoadConsole_ModeToString(uint32_t mode)
{
  switch ((ElectronicLoadMode_t)mode)
  {
    case ELECTRONIC_LOAD_MODE_CR:
      return "cr";
    case ELECTRONIC_LOAD_MODE_CP:
      return "cp";
    case ELECTRONIC_LOAD_MODE_CC:
    default:
      return "cc";
  }
}

static const char *ELoadConsole_FaultToString(uint32_t fault_code)
{
  switch ((ElectronicLoadFault_t)fault_code)
  {
    case ELECTRONIC_LOAD_FAULT_ADC_TIMEOUT:
      return "adc_timeout";
    case ELECTRONIC_LOAD_FAULT_I2C:
      return "i2c";
    case ELECTRONIC_LOAD_FAULT_OCP:
      return "ocp";
    case ELECTRONIC_LOAD_FAULT_OVP:
      return "ovp";
    case ELECTRONIC_LOAD_FAULT_OTP:
      return "otp";
    case ELECTRONIC_LOAD_FAULT_NONE:
    default:
      return "none";
  }
}

static int32_t ELoadConsole_Stricmp(const char *lhs, const char *rhs)
{
  int32_t diff;

  while ((*lhs != '\0') && (*rhs != '\0'))
  {
    diff = (int32_t)tolower((unsigned char)*lhs) - (int32_t)tolower((unsigned char)*rhs);
    if (diff != 0)
    {
      return diff;
    }

    lhs++;
    rhs++;
  }

  return (int32_t)tolower((unsigned char)*lhs) - (int32_t)tolower((unsigned char)*rhs);
}

static uint8_t ELoadConsole_ParseBool(const char *text, uint8_t *value)
{
  if ((ELoadConsole_Stricmp(text, "1") == 0) ||
      (ELoadConsole_Stricmp(text, "on") == 0) ||
      (ELoadConsole_Stricmp(text, "true") == 0) ||
      (ELoadConsole_Stricmp(text, "enable") == 0))
  {
    *value = 1U;
    return 1U;
  }

  if ((ELoadConsole_Stricmp(text, "0") == 0) ||
      (ELoadConsole_Stricmp(text, "off") == 0) ||
      (ELoadConsole_Stricmp(text, "false") == 0) ||
      (ELoadConsole_Stricmp(text, "disable") == 0))
  {
    *value = 0U;
    return 1U;
  }

  return 0U;
}

static uint8_t ELoadConsole_ParseFloat(const char *text, float *value)
{
  char *end_ptr;

  *value = strtof(text, &end_ptr);
  return (uint8_t)((end_ptr != text) && (*end_ptr == '\0'));
}

static uint8_t ELoadConsole_ParseUint32(const char *text, uint32_t *value)
{
  char *end_ptr;
  unsigned long parsed_value;

  parsed_value = strtoul(text, &end_ptr, 10);
  if ((end_ptr == text) || (*end_ptr != '\0'))
  {
    return 0U;
  }

  *value = (uint32_t)parsed_value;
  return 1U;
}

static void ELoadConsole_Printf(const char *format, ...)
{
  va_list args;
  char tx_buffer[ELOAD_CONSOLE_TX_BUFFER_SIZE];
  int32_t length;

  va_start(args, format);
  length = vsnprintf(tx_buffer, sizeof(tx_buffer), format, args);
  va_end(args);

  if (length < 0)
  {
    return;
  }

  if ((uint32_t)length >= sizeof(tx_buffer))
  {
    length = (int32_t)sizeof(tx_buffer) - 1;
  }

  (void)HAL_UART_Transmit(&huart1, (uint8_t *)tx_buffer, (uint16_t)length, 100U);
}

static void ELoadConsole_WriteByte(uint8_t byte)
{
  (void)HAL_UART_Transmit(&huart1, &byte, 1U, 20U);
}

static void ELoadConsole_PrintHelp(void)
{
  ELoadConsole_Printf("\r\nCommands:\r\n");
  ELoadConsole_Printf("  status\r\n");
  ELoadConsole_Printf("  probe\r\n");
  ELoadConsole_Printf("  cal vin <actual_V>\r\n");
  ELoadConsole_Printf("  enable <0|1>\r\n");
  ELoadConsole_Printf("  mode <cc|cr|cp>\r\n");
  ELoadConsole_Printf("  set i <A> | set r <ohm> | set p <W>\r\n");
  ELoadConsole_Printf("  set cp <kp|ki|kd> <x>\r\n");
  ELoadConsole_Printf("  set r_i_min <A> | set cp_trim <A>\r\n");
  ELoadConsole_Printf("  set map_gain <V/A> | set map_offset <V> | set i_min <A> | set i_max <A>\r\n");
  ELoadConsole_Printf("  set ical_gain <x> | set ical_offset <A>\r\n");
  ELoadConsole_Printf("  set vcal_gain <x> | set vcal_offset <V>\r\n");
  ELoadConsole_Printf("  set dac <V> | set manual <0|1> | set ctrl <0|1>\r\n");
  ELoadConsole_Printf("  set protect <0|1> | set ocp <A> | set ovp <V> | set otp <C>\r\n");
  ELoadConsole_Printf("  set timeout <ms> | set period <ms> | set adc_limit <n> | set i2c_limit <n>\r\n");
  ELoadConsole_Printf("  set shunt <ohm> | set gain <x> | set divider <x>\r\n");
  ELoadConsole_Printf("  set fan_auto <0|1> | set fan_duty <pct> | set fan_min <pct> | set fan_max <pct>\r\n");
  ELoadConsole_Printf("  set fan_tmin <C> | set fan_tmax <C> | set fan_ppr <n> | set fan_sample <ms>\r\n");
  ELoadConsole_Printf("  clear\r\n");
}

static void ELoadConsole_PrintStatus(void)
{
  ElectronicLoadContext_t status = *ELoadConsole_GetContext();
  uint32_t sys_en_state = (HAL_GPIO_ReadPin(SYS_EN_GPIO_Port, SYS_EN_Pin) == GPIO_PIN_SET) ? 1U : 0U;
  uint32_t sys_en_odr = ((SYS_EN_GPIO_Port->ODR & SYS_EN_Pin) != 0U) ? 1U : 0U;
  uint32_t sys_en_mode = (SYS_EN_GPIO_Port->MODER >> (14U * 2U)) & 0x3U;

  ELoadConsole_Printf("\r\nmode req=%s active=%s en=%u sys_en=%lu odr=%lu mode=%lu ctrl=%u manual=%u fault=%s latched=%u\r\n",
                      ELoadConsole_ModeToString(status.requested_mode),
                      ELoadConsole_ModeToString(status.active_mode),
                      status.output_enable_request,
                      (unsigned long)sys_en_state,
                      (unsigned long)sys_en_odr,
                      (unsigned long)sys_en_mode,
                      status.control_enable,
                      status.manual_dac_override,
                      ELoadConsole_FaultToString(status.fault_code),
                      status.fault_latched);
  ELoadConsole_Printf("target I=%.3fA R=%.3fohm P=%.3fW | cmd I=%.3fA | meas I=%.3fA Vin=%.3fV P=%.3fW R=%.3fohm Temp=%.2fC\r\n",
                      status.target_current_a,
                      status.target_resistance_ohm,
                      status.target_power_w,
                      status.commanded_current_a,
                      status.measured_current_a,
                      status.measured_voltage_v,
                      status.measured_power_w,
                      status.measured_resistance_ohm,
                      status.measured_temp_c);
  ELoadConsole_Printf("i raw=%.3fA cal=%.3fA gain=%.6f offset=%.6fA\r\n",
                      status.measured_current_raw_a,
                      status.measured_current_a,
                      status.current_calibration_gain,
                      status.current_calibration_offset_a);
  ELoadConsole_Printf("vin raw=%.3fV cal=%.3fV gain=%.6f offset=%.6fV divider=%.2f\r\n",
                      status.measured_voltage_raw_v,
                      status.measured_voltage_v,
                      status.voltage_calibration_gain,
                      status.voltage_calibration_offset_v,
                      status.voltage_divider_ratio);
  ELoadConsole_Printf("dac=%.3fV(code=%u) map gain=%.4fV/A offset=%.4fV Imin=%.3fA Imax=%.3fA\r\n",
                      status.dac_command_voltage_v,
                      status.dac_code,
                      status.current_setpoint_gain_v_per_a,
                      status.current_setpoint_offset_v,
                      status.current_command_min_a,
                      status.current_command_max_a);
  ELoadConsole_Printf("cr calc=%.3fA | cp ff=%.3fA pid=%.3fA\r\n",
                      status.cr_feedforward_current_a,
                      status.cp_feedforward_current_a,
                      status.cp_pid_trim_current_a);
  ELoadConsole_Printf("cp kp=%.4f ki=%.4f kd=%.4f\r\n",
                      status.cp_pid.params.kp,
                      status.cp_pid.params.ki,
                      status.cp_pid.params.kd);
  ELoadConsole_Printf("r raw=%.3fohm filt=%.3fohm valid=%u db=%u alpha=%.2f deadband=%.3fohm\r\n",
                      status.measured_resistance_raw_ohm,
                      status.filtered_resistance_ohm,
                      status.resistance_measurement_valid,
                      status.cr_deadband_active,
                      status.cr_resistance_filter_alpha,
                      status.cr_resistance_deadband_ohm);
  ELoadConsole_Printf("r_i_min=%.3fA cp_trim=%.3fA\r\n",
                      status.resistance_measurement_min_current_a,
                      status.cp_pid_trim_limit_a);
  ELoadConsole_Printf("sense shunt=%.6fohm gain=%.2f divider=%.2f\r\n",
                      status.current_shunt_ohm,
                      status.current_amplifier_gain,
                      status.voltage_divider_ratio);
  ELoadConsole_Printf("protect en=%u ocp=%.3fA ovp=%.3fV otp=%.2fC | adc_limit=%lu i2c_limit=%lu timeout=%lums period=%lums\r\n",
                      status.protection_enable,
                      status.over_current_trip_a,
                      status.over_voltage_trip_v,
                      status.over_temp_trip_c,
                      (unsigned long)status.adc_fail_limit,
                      (unsigned long)status.i2c_fail_limit,
                      (unsigned long)status.adc_timeout_ms,
                      (unsigned long)status.control_period_ms);
  ELoadConsole_Printf("fan auto=%u duty=%.1f%% rpm=%lu ppr=%lu tmin=%.1fC tmax=%.1fC\r\n",
                      status.fan_auto_enable,
                      status.fan_current_duty_pct,
                      (unsigned long)status.fan_rpm,
                      (unsigned long)status.fan_pulses_per_revolution,
                      status.fan_temp_min_c,
                      status.fan_temp_max_c);
  ELoadConsole_Printf("trip I=%.3fA V=%.3fV T=%.2fC | adc_to=%lu i2c_err=%lu ovf=%lu latch=%lu\r\n",
                      status.last_trip_current_a,
                      status.last_trip_voltage_v,
                      status.last_trip_temp_c,
                      (unsigned long)status.adc_timeout_count,
                      (unsigned long)status.i2c_error_count,
                      (unsigned long)status.console_rx_overflow_count,
                      (unsigned long)status.fault_latch_count);
  ELoadConsole_Printf("raw temp_adc=%u adc3_in=%.6fV last_hal=%lu adc_irq=%lu\r\n",
                      status.raw_temp_adc,
                      status.sensed_voltage_input_v,
                      (unsigned long)status.last_hal_status,
                      (unsigned long)status.adc_ready_irq_count);
}

static void ELoadConsole_ProbeI2C(void)
{
  HAL_StatusTypeDef ads_status;
  HAL_StatusTypeDef dac_status;

  ads_status = HAL_I2C_IsDeviceReady(&hi2c1, (uint16_t)(ADS1115_ADDRESS_GND << 1U), 2U, 20U);
  dac_status = HAL_I2C_IsDeviceReady(&hi2c1, (uint16_t)(MCP4725_ADDRESS_VDD << 1U), 2U, 20U);

  ELoadConsole_Printf("probe i2c1 ads1115(0x48)=%lu dac(0x61)=%lu\r\n",
                      (unsigned long)ads_status,
                      (unsigned long)dac_status);
}

static uint8_t ELoadConsole_SetPidValue(PID_Controller_t *pid, const char *parameter_name, float value)
{
  if (ELoadConsole_Stricmp(parameter_name, "kp") == 0)
  {
    pid->params.kp = value;
    return 1U;
  }

  if (ELoadConsole_Stricmp(parameter_name, "ki") == 0)
  {
    pid->params.ki = value;
    return 1U;
  }

  if (ELoadConsole_Stricmp(parameter_name, "kd") == 0)
  {
    pid->params.kd = value;
    return 1U;
  }

  return 0U;
}

static uint8_t ELoadConsole_Tokenize(char *line, char **tokens, uint8_t max_tokens)
{
  uint8_t token_count = 0U;
  char *token;

  token = strtok(line, " \t");
  while ((token != NULL) && (token_count < max_tokens))
  {
    tokens[token_count++] = token;
    token = strtok(NULL, " \t");
  }

  return token_count;
}

static void ELoadConsole_HandleSetCommand(uint8_t argc, char **argv)
{
  ElectronicLoadContext_t *ctx = ELoadConsole_GetContext();
  float float_value;
  uint32_t uint_value;
  uint8_t bool_value;
  uint8_t ok = 0U;

  if (argc < 3U)
  {
    ELoadConsole_Printf("ERR set syntax\r\n");
    return;
  }

  if ((ELoadConsole_Stricmp(argv[1], "i") == 0) && ELoadConsole_ParseFloat(argv[2], &float_value))
  {
    ctx->target_current_a = float_value;
    ok = 1U;
  }
  else if ((ELoadConsole_Stricmp(argv[1], "r") == 0) && ELoadConsole_ParseFloat(argv[2], &float_value))
  {
    ctx->target_resistance_ohm = float_value;
    ok = 1U;
  }
  else if ((ELoadConsole_Stricmp(argv[1], "p") == 0) && ELoadConsole_ParseFloat(argv[2], &float_value))
  {
    ctx->target_power_w = float_value;
    ok = 1U;
  }
  else if ((ELoadConsole_Stricmp(argv[1], "dac") == 0) && ELoadConsole_ParseFloat(argv[2], &float_value))
  {
    ctx->manual_dac_voltage_v = float_value;
    ok = 1U;
  }
  else if ((ELoadConsole_Stricmp(argv[1], "map_gain") == 0) && ELoadConsole_ParseFloat(argv[2], &float_value))
  {
    ctx->current_setpoint_gain_v_per_a = float_value;
    ok = 1U;
  }
  else if ((ELoadConsole_Stricmp(argv[1], "map_offset") == 0) && ELoadConsole_ParseFloat(argv[2], &float_value))
  {
    ctx->current_setpoint_offset_v = float_value;
    ok = 1U;
  }
  else if ((ELoadConsole_Stricmp(argv[1], "ical_gain") == 0) && ELoadConsole_ParseFloat(argv[2], &float_value))
  {
    ctx->current_calibration_gain = float_value;
    ok = 1U;
  }
  else if ((ELoadConsole_Stricmp(argv[1], "ical_offset") == 0) && ELoadConsole_ParseFloat(argv[2], &float_value))
  {
    ctx->current_calibration_offset_a = float_value;
    ok = 1U;
  }
  else if ((ELoadConsole_Stricmp(argv[1], "vcal_gain") == 0) && ELoadConsole_ParseFloat(argv[2], &float_value))
  {
    ctx->voltage_calibration_gain = float_value;
    ok = 1U;
  }
  else if ((ELoadConsole_Stricmp(argv[1], "vcal_offset") == 0) && ELoadConsole_ParseFloat(argv[2], &float_value))
  {
    ctx->voltage_calibration_offset_v = float_value;
    ok = 1U;
  }
  else if ((ELoadConsole_Stricmp(argv[1], "i_min") == 0) && ELoadConsole_ParseFloat(argv[2], &float_value))
  {
    ctx->current_command_min_a = float_value;
    ok = 1U;
  }
  else if ((ELoadConsole_Stricmp(argv[1], "r_i_min") == 0) && ELoadConsole_ParseFloat(argv[2], &float_value))
  {
    ctx->resistance_measurement_min_current_a = float_value;
    ok = 1U;
  }
  else if ((ELoadConsole_Stricmp(argv[1], "r_alpha") == 0) && ELoadConsole_ParseFloat(argv[2], &float_value))
  {
    ctx->cr_resistance_filter_alpha = float_value;
    ok = 1U;
  }
  else if ((ELoadConsole_Stricmp(argv[1], "r_deadband") == 0) && ELoadConsole_ParseFloat(argv[2], &float_value))
  {
    ctx->cr_resistance_deadband_ohm = float_value;
    ok = 1U;
  }
  else if ((ELoadConsole_Stricmp(argv[1], "cr_trim") == 0) && ELoadConsole_ParseFloat(argv[2], &float_value))
  {
    ctx->cr_pid_trim_limit_a = float_value;
    ok = 1U;
  }
  else if ((ELoadConsole_Stricmp(argv[1], "cp_trim") == 0) && ELoadConsole_ParseFloat(argv[2], &float_value))
  {
    ctx->cp_pid_trim_limit_a = float_value;
    ok = 1U;
  }
  else if ((ELoadConsole_Stricmp(argv[1], "i_max") == 0) && ELoadConsole_ParseFloat(argv[2], &float_value))
  {
    ctx->current_command_max_a = float_value;
    ok = 1U;
  }
  else if ((ELoadConsole_Stricmp(argv[1], "manual") == 0) && ELoadConsole_ParseBool(argv[2], &bool_value))
  {
    ctx->manual_dac_override = bool_value;
    ok = 1U;
  }
  else if ((ELoadConsole_Stricmp(argv[1], "ctrl") == 0) && ELoadConsole_ParseBool(argv[2], &bool_value))
  {
    ctx->control_enable = bool_value;
    ok = 1U;
  }
  else if ((ELoadConsole_Stricmp(argv[1], "protect") == 0) && ELoadConsole_ParseBool(argv[2], &bool_value))
  {
    ctx->protection_enable = bool_value;
    ok = 1U;
  }
  else if ((ELoadConsole_Stricmp(argv[1], "ocp") == 0) && ELoadConsole_ParseFloat(argv[2], &float_value))
  {
    ctx->over_current_trip_a = float_value;
    ok = 1U;
  }
  else if ((ELoadConsole_Stricmp(argv[1], "ovp") == 0) && ELoadConsole_ParseFloat(argv[2], &float_value))
  {
    ctx->over_voltage_trip_v = float_value;
    ok = 1U;
  }
  else if ((ELoadConsole_Stricmp(argv[1], "otp") == 0) && ELoadConsole_ParseFloat(argv[2], &float_value))
  {
    ctx->over_temp_trip_c = float_value;
    ok = 1U;
  }
  else if ((ELoadConsole_Stricmp(argv[1], "adc_limit") == 0) && ELoadConsole_ParseUint32(argv[2], &uint_value))
  {
    ctx->adc_fail_limit = uint_value;
    ok = 1U;
  }
  else if ((ELoadConsole_Stricmp(argv[1], "i2c_limit") == 0) && ELoadConsole_ParseUint32(argv[2], &uint_value))
  {
    ctx->i2c_fail_limit = uint_value;
    ok = 1U;
  }
  else if ((ELoadConsole_Stricmp(argv[1], "timeout") == 0) && ELoadConsole_ParseUint32(argv[2], &uint_value))
  {
    ctx->adc_timeout_ms = uint_value;
    ok = 1U;
  }
  else if ((ELoadConsole_Stricmp(argv[1], "period") == 0) && ELoadConsole_ParseUint32(argv[2], &uint_value))
  {
    ctx->control_period_ms = uint_value;
    ok = 1U;
  }
  else if ((ELoadConsole_Stricmp(argv[1], "divider") == 0) && ELoadConsole_ParseFloat(argv[2], &float_value))
  {
    ctx->voltage_divider_ratio = float_value;
    ok = 1U;
  }
  else if ((ELoadConsole_Stricmp(argv[1], "shunt") == 0) && ELoadConsole_ParseFloat(argv[2], &float_value))
  {
    ctx->current_shunt_ohm = float_value;
    ok = 1U;
  }
  else if ((ELoadConsole_Stricmp(argv[1], "gain") == 0) && ELoadConsole_ParseFloat(argv[2], &float_value))
  {
    ctx->current_amplifier_gain = float_value;
    ok = 1U;
  }
  else if ((ELoadConsole_Stricmp(argv[1], "fan_auto") == 0) && ELoadConsole_ParseBool(argv[2], &bool_value))
  {
    ctx->fan_auto_enable = bool_value;
    ok = 1U;
  }
  else if ((ELoadConsole_Stricmp(argv[1], "fan_duty") == 0) && ELoadConsole_ParseFloat(argv[2], &float_value))
  {
    ctx->fan_manual_duty_pct = float_value;
    ok = 1U;
  }
  else if ((ELoadConsole_Stricmp(argv[1], "fan_min") == 0) && ELoadConsole_ParseFloat(argv[2], &float_value))
  {
    ctx->fan_min_duty_pct = float_value;
    ok = 1U;
  }
  else if ((ELoadConsole_Stricmp(argv[1], "fan_max") == 0) && ELoadConsole_ParseFloat(argv[2], &float_value))
  {
    ctx->fan_max_duty_pct = float_value;
    ok = 1U;
  }
  else if ((ELoadConsole_Stricmp(argv[1], "fan_tmin") == 0) && ELoadConsole_ParseFloat(argv[2], &float_value))
  {
    ctx->fan_temp_min_c = float_value;
    ok = 1U;
  }
  else if ((ELoadConsole_Stricmp(argv[1], "fan_tmax") == 0) && ELoadConsole_ParseFloat(argv[2], &float_value))
  {
    ctx->fan_temp_max_c = float_value;
    ok = 1U;
  }
  else if ((ELoadConsole_Stricmp(argv[1], "fan_ppr") == 0) && ELoadConsole_ParseUint32(argv[2], &uint_value))
  {
    ctx->fan_pulses_per_revolution = uint_value;
    ok = 1U;
  }
  else if ((ELoadConsole_Stricmp(argv[1], "fan_sample") == 0) && ELoadConsole_ParseUint32(argv[2], &uint_value))
  {
    ctx->fan_sample_period_ms = uint_value;
    ok = 1U;
  }
  else if ((argc >= 4U) && (ELoadConsole_Stricmp(argv[1], "cp") == 0) &&
           ELoadConsole_ParseFloat(argv[3], &float_value))
  {
    ok = ELoadConsole_SetPidValue(&ctx->cp_pid, argv[2], float_value);
    if (ok != 0U)
    {
      PID_Reset(&ctx->cp_pid, 0.0f, ctx->measured_power_w);
    }
  }
  if (ok != 0U)
  {
    if (ctx->current_command_min_a < 0.0f)
    {
      ctx->current_command_min_a = 0.0f;
    }

    if (ctx->current_command_max_a < ctx->current_command_min_a)
    {
      ctx->current_command_max_a = ctx->current_command_min_a;
    }

    if (ctx->target_current_a < 0.0f)
    {
      ctx->target_current_a = 0.0f;
    }

    if (ctx->target_power_w < 0.0f)
    {
      ctx->target_power_w = 0.0f;
    }

    if (ctx->target_resistance_ohm < 0.0f)
    {
      ctx->target_resistance_ohm = 0.0f;
    }

    if (ctx->voltage_calibration_gain < 0.0f)
    {
      ctx->voltage_calibration_gain = 0.0f;
    }

    if (ctx->current_calibration_gain < 0.0f)
    {
      ctx->current_calibration_gain = 0.0f;
    }

    if (ctx->resistance_measurement_min_current_a < 0.0f)
    {
      ctx->resistance_measurement_min_current_a = 0.0f;
    }

    if (ctx->cr_resistance_filter_alpha < 0.0f)
    {
      ctx->cr_resistance_filter_alpha = 0.0f;
    }

    if (ctx->cr_resistance_filter_alpha > 1.0f)
    {
      ctx->cr_resistance_filter_alpha = 1.0f;
    }

    if (ctx->cr_resistance_deadband_ohm < 0.0f)
    {
      ctx->cr_resistance_deadband_ohm = 0.0f;
    }

    if (ctx->cr_pid_trim_limit_a < 0.0f)
    {
      ctx->cr_pid_trim_limit_a = 0.0f;
    }

    if (ctx->cp_pid_trim_limit_a < 0.0f)
    {
      ctx->cp_pid_trim_limit_a = 0.0f;
    }

    ELoadConsole_Printf("OK\r\n");
  }
  else
  {
    ELoadConsole_Printf("ERR unsupported set\r\n");
  }
}

static void ELoadConsole_HandleCommand(char *line)
{
  char *argv[6];
  uint8_t argc;
  ElectronicLoadContext_t *ctx = ELoadConsole_GetContext();
  uint8_t bool_value;
  float float_value;

  argc = ELoadConsole_Tokenize(line, argv, 6U);
  if (argc == 0U)
  {
    return;
  }

  if (ELoadConsole_Stricmp(argv[0], "help") == 0)
  {
    ELoadConsole_PrintHelp();
  }
  else if (ELoadConsole_Stricmp(argv[0], "status") == 0)
  {
    ELoadConsole_PrintStatus();
  }
  else if (ELoadConsole_Stricmp(argv[0], "probe") == 0)
  {
    ELoadConsole_ProbeI2C();
  }
  else if ((ELoadConsole_Stricmp(argv[0], "enable") == 0) && (argc >= 2U) &&
           ELoadConsole_ParseBool(argv[1], &bool_value))
  {
    ctx->output_enable_request = bool_value;
    HAL_GPIO_WritePin(SYS_EN_GPIO_Port,
                      SYS_EN_Pin,
                      ((ctx->output_enable_request != 0U) && (ctx->fault_latched == 0U)) ? GPIO_PIN_SET : GPIO_PIN_RESET);
    ELoadConsole_Printf("OK\r\n");
  }
  else if ((ELoadConsole_Stricmp(argv[0], "mode") == 0) && (argc >= 2U))
  {
    if (ELoadConsole_Stricmp(argv[1], "cc") == 0)
    {
      ctx->requested_mode = ELECTRONIC_LOAD_MODE_CC;
      ELoadConsole_Printf("OK\r\n");
    }
    else if (ELoadConsole_Stricmp(argv[1], "cr") == 0)
    {
      ctx->requested_mode = ELECTRONIC_LOAD_MODE_CR;
      ELoadConsole_Printf("OK\r\n");
    }
    else if (ELoadConsole_Stricmp(argv[1], "cp") == 0)
    {
      ctx->requested_mode = ELECTRONIC_LOAD_MODE_CP;
      ELoadConsole_Printf("OK\r\n");
    }
    else
    {
      ELoadConsole_Printf("ERR mode not ready\r\n");
    }
  }
  else if ((ELoadConsole_Stricmp(argv[0], "cal") == 0) && (argc >= 3U) &&
           (ELoadConsole_Stricmp(argv[1], "vin") == 0) &&
           ELoadConsole_ParseFloat(argv[2], &float_value))
  {
    if (ctx->measurement_valid == 0U)
    {
      ELoadConsole_Printf("ERR vin not valid\r\n");
    }
    else
    {
      ctx->voltage_calibration_offset_v = float_value -
                                          (ctx->measured_voltage_raw_v * ctx->voltage_calibration_gain);
      ELoadConsole_Printf("OK vin_offset=%.6f raw=%.6f cal=%.6f actual=%.6f\r\n",
                          ctx->voltage_calibration_offset_v,
                          ctx->measured_voltage_raw_v,
                          ctx->measured_voltage_v,
                          float_value);
    }
  }
  else if (ELoadConsole_Stricmp(argv[0], "set") == 0)
  {
    ELoadConsole_HandleSetCommand(argc, argv);
  }
  else if ((ELoadConsole_Stricmp(argv[0], "clear") == 0) ||
           ((ELoadConsole_Stricmp(argv[0], "fault") == 0) && (argc >= 2U) &&
            (ELoadConsole_Stricmp(argv[1], "clear") == 0)))
  {
    ctx->clear_fault_request = 1U;
    ELoadConsole_Printf("OK fault clear requested\r\n");
  }
  else
  {
    ELoadConsole_Printf("ERR unknown command\r\n");
  }
}

void ELoadConsole_InitState(void)
{
  s_console_telemetry_elapsed_ms = 0U;
}

void ELoadConsole_HandleLine(char *line)
{
  ELoadConsole_HandleCommand(line);
}

void ELoadConsole_Init(void)
{
  ELoadConsole_InitState();
  ConsoleRouter_Init();
  ELoadConsole_Printf("\r\nElectronic load console ready on USART1 115200\r\n");
  ELoadConsole_Printf("Type 'help' for commands, end with Enter\r\n");
}

void ELoadConsole_Process(void)
{
  ConsoleRouter_Process();
}

void ELoadConsole_ProcessTelemetry(uint32_t elapsed_ms)
{
  ElectronicLoadContext_t status = *ELoadConsole_GetContext();

  if ((status.output_enable_request == 0U) ||
      (status.fault_latched != 0U) ||
      (status.measurement_valid == 0U) ||
      (status.manual_dac_override != 0U) ||
      (status.control_enable == 0U))
  {
    s_console_telemetry_elapsed_ms = 0U;
    return;
  }

  if ((status.active_mode != ELECTRONIC_LOAD_MODE_CR) &&
      (status.active_mode != ELECTRONIC_LOAD_MODE_CP))
  {
    s_console_telemetry_elapsed_ms = 0U;
    return;
  }

  s_console_telemetry_elapsed_ms += elapsed_ms;
  if (s_console_telemetry_elapsed_ms < ELOAD_CONSOLE_TELEMETRY_MS)
  {
    return;
  }

  s_console_telemetry_elapsed_ms = 0U;

  if (status.active_mode == ELECTRONIC_LOAD_MODE_CR)
  {
    ELoadConsole_Printf("CR_MON:%.6f,%.6f,%.6f,%.6f\n",
                        status.measured_resistance_ohm,
                        status.measured_voltage_v,
                        status.measured_current_a,
                        status.target_resistance_ohm);
  }
  else if (status.active_mode == ELECTRONIC_LOAD_MODE_CP)
  {
    ELoadConsole_Printf("CP_MON:%.6f,%.6f,%.6f,%.6f\n",
                        status.measured_power_w,
                        status.measured_voltage_v,
                        status.measured_current_a,
                        status.target_power_w);
  }
}
