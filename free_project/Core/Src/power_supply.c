/* Includes ------------------------------------------------------------------*/
#include "power_supply.h"

#include "FreeRTOS.h"
#include "i2c.h"
#include "main.h"
#include "task.h"

volatile PowerSupplyContext_t g_power_supply = {0};

static ADS1115_Handle_t s_power_ads1115;
static MCP4725_Handle_t s_power_mcp4725;
static TaskHandle_t s_power_task_handle = NULL;

static PowerSupplyContext_t *PowerSupply_GetContext(void)
{
  return (PowerSupplyContext_t *)&g_power_supply;
}

static void PowerSupply_SetEnablePin(uint8_t enable)
{
  HAL_GPIO_WritePin(EN_POWER_GPIO_Port,
                    EN_POWER_Pin,
                    (enable != 0U) ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

static void PowerSupply_LoadDefaults(PowerSupplyContext_t *ctx)
{
  *ctx = (PowerSupplyContext_t){0};
  ctx->requested_mode = POWER_SUPPLY_MODE_CV;
  ctx->active_mode = POWER_SUPPLY_MODE_CV;
  ctx->fault_code = POWER_SUPPLY_FAULT_NONE;
  ctx->last_hal_status = HAL_OK;
  ctx->control_period_ms = 10U;
  ctx->adc_timeout_ms = 10U;
  ctx->adc_fail_limit = 3U;
  ctx->i2c_fail_limit = 3U;
  ctx->measurement_valid = 0U;
  ctx->output_enable_request = 0U;
  ctx->control_enable = 0U;
  ctx->manual_dac_override = 1U;
  ctx->target_voltage_v = 0.0f;
  ctx->target_current_a = 0.0f;
  ctx->current_limit_a = 0.0f;
  ctx->voltage_divider_ratio = 10.0f;
  ctx->current_shunt_ohm = 0.01f;
  ctx->current_amplifier_gain = 50.0f;
  ctx->voltage_calibration_gain = 1.0f;
  ctx->voltage_calibration_offset_v = 0.0f;
  ctx->current_calibration_gain = 1.0f;
  ctx->current_calibration_offset_a = 0.0f;
  ctx->dac_min_voltage_v = 0.0f;
  ctx->dac_max_voltage_v = 3.0f;
  ctx->dac_safe_voltage_v = 3.0f;
  ctx->dac_command_voltage_v = 3.0f;
  ctx->manual_dac_voltage_v = 3.0f;
  ctx->cv_map_gain = 0.1f;
  ctx->cv_map_offset_v = 3.0f;
  ctx->cv_mapped_dac_v = 3.0f;
  PID_Reset(&ctx->voltage_pid, 0.0f, 0.0f);
  PID_Reset(&ctx->current_pid, 0.0f, 0.0f);
}

static uint32_t PowerSupply_GetPeriodMs(const PowerSupplyContext_t *ctx)
{
  return (ctx->control_period_ms == 0U) ? 1U : ctx->control_period_ms;
}

static uint32_t PowerSupply_GetTimeoutMs(const PowerSupplyContext_t *ctx)
{
  return (ctx->adc_timeout_ms == 0U) ? 1U : ctx->adc_timeout_ms;
}

static HAL_StatusTypeDef PowerSupply_SampleChannel(PowerSupplyContext_t *ctx,
                                                   ADS1115_Channel_t channel,
                                                   int16_t *raw_code,
                                                   float *input_voltage)
{
  HAL_StatusTypeDef status;
  TickType_t timeout_ticks;

  while (ulTaskNotifyTake(pdTRUE, 0U) != 0U)
  {
  }

  status = ADS1115_StartSingleEnded(&s_power_ads1115, channel);
  if (status != HAL_OK)
  {
    ctx->i2c_error_count++;
    ctx->consecutive_i2c_failures++;
    ctx->last_hal_status = (uint32_t)status;
    ctx->fault_code = POWER_SUPPLY_FAULT_I2C;
    return status;
  }

  timeout_ticks = pdMS_TO_TICKS(PowerSupply_GetTimeoutMs(ctx));
  if (timeout_ticks == 0U)
  {
    timeout_ticks = 1U;
  }

  if (ulTaskNotifyTake(pdTRUE, timeout_ticks) == 0U)
  {
    status = ADS1115_WaitConversionReady(&s_power_ads1115, PowerSupply_GetTimeoutMs(ctx));
    if (status != HAL_OK)
    {
      if (status == HAL_TIMEOUT)
      {
        ctx->adc_timeout_count++;
        ctx->consecutive_adc_failures++;
        ctx->fault_code = POWER_SUPPLY_FAULT_ADC_TIMEOUT;
      }
      else
      {
        ctx->i2c_error_count++;
        ctx->consecutive_i2c_failures++;
        ctx->fault_code = POWER_SUPPLY_FAULT_I2C;
      }

      ctx->last_hal_status = (uint32_t)status;
      return status;
    }
  }

  status = ADS1115_ReadRaw(&s_power_ads1115, raw_code);
  if (status != HAL_OK)
  {
    ctx->i2c_error_count++;
    ctx->consecutive_i2c_failures++;
    ctx->last_hal_status = (uint32_t)status;
    ctx->fault_code = POWER_SUPPLY_FAULT_I2C;
    return status;
  }

  *input_voltage = ADS1115_RawToVoltage(&s_power_ads1115, *raw_code);
  if (*input_voltage < 0.0f)
  {
    *input_voltage = 0.0f;
  }

  return HAL_OK;
}

static HAL_StatusTypeDef PowerSupply_RefreshMeasurements(PowerSupplyContext_t *ctx)
{
  HAL_StatusTypeDef status;

  status = PowerSupply_SampleChannel(ctx,
                                     ADS1115_CHANNEL_0,
                                     &ctx->raw_voltage_code,
                                     &ctx->sensed_voltage_input_v);
  if (status != HAL_OK)
  {
    ctx->measurement_valid = 0U;
    return status;
  }

  status = PowerSupply_SampleChannel(ctx,
                                     ADS1115_CHANNEL_1,
                                     &ctx->raw_current_code,
                                     &ctx->sensed_current_input_v);
  if (status != HAL_OK)
  {
    ctx->measurement_valid = 0U;
    return status;
  }

  ctx->measured_voltage_raw_v = ctx->sensed_voltage_input_v * ctx->voltage_divider_ratio;
  ctx->measured_voltage_v = (ctx->measured_voltage_raw_v * ctx->voltage_calibration_gain) +
                            ctx->voltage_calibration_offset_v;
  if (ctx->measured_voltage_v < 0.0f)
  {
    ctx->measured_voltage_v = 0.0f;
  }

  if ((ctx->current_shunt_ohm <= 0.0f) || (ctx->current_amplifier_gain <= 0.0f))
  {
    ctx->last_hal_status = HAL_ERROR;
    ctx->measurement_valid = 0U;
    return HAL_ERROR;
  }

  ctx->measured_current_raw_a = ctx->sensed_current_input_v /
                                (ctx->current_shunt_ohm * ctx->current_amplifier_gain);
  ctx->measured_current_a = (ctx->measured_current_raw_a * ctx->current_calibration_gain) +
                            ctx->current_calibration_offset_a;
  if (ctx->measured_current_a < 0.0f)
  {
    ctx->measured_current_a = 0.0f;
  }

  ctx->measurement_valid = 1U;
  ctx->consecutive_adc_failures = 0U;
  ctx->consecutive_i2c_failures = 0U;
  ctx->fault_code = POWER_SUPPLY_FAULT_NONE;
  ctx->last_hal_status = HAL_OK;
  return HAL_OK;
}

HAL_StatusTypeDef PowerSupply_SetDacVoltage(float dac_voltage_v)
{
  HAL_StatusTypeDef status;
  PowerSupplyContext_t *ctx = PowerSupply_GetContext();

  dac_voltage_v = PID_Clamp(dac_voltage_v, ctx->dac_min_voltage_v, ctx->dac_max_voltage_v);
  status = MCP4725_SetVoltage(&s_power_mcp4725, dac_voltage_v, &ctx->dac_code);
  ctx->dac_command_voltage_v = dac_voltage_v;
  ctx->manual_dac_voltage_v = dac_voltage_v;
  ctx->last_hal_status = (uint32_t)status;

  if (status != HAL_OK)
  {
    ctx->i2c_error_count++;
  }

  return status;
}

void PowerSupply_SetOutputEnable(uint8_t enable)
{
  PowerSupplyContext_t *ctx = PowerSupply_GetContext();

  ctx->output_enable_request = (enable != 0U) ? 1U : 0U;
  PowerSupply_SetEnablePin(ctx->output_enable_request);
}

void PowerSupply_Init(void)
{
  PowerSupplyContext_t *ctx = PowerSupply_GetContext();
  HAL_StatusTypeDef status;

  PowerSupply_LoadDefaults(ctx);
  s_power_task_handle = NULL;
  PowerSupply_SetEnablePin(0U);

  status = ADS1115_Init(&s_power_ads1115, &hi2c2, ADS1115_ADDRESS_GND);
  if (status != HAL_OK)
  {
    ctx->last_hal_status = (uint32_t)status;
    ctx->i2c_error_count++;
  }

  status = MCP4725_Init(&s_power_mcp4725, &hi2c2, MCP4725_ADDRESS_GND, 5.0f);
  if (status != HAL_OK)
  {
    ctx->last_hal_status = (uint32_t)status;
    ctx->i2c_error_count++;
  }

  (void)PowerSupply_SetDacVoltage(ctx->dac_safe_voltage_v);
}

void PowerSupply_Task(void const *argument)
{
  PowerSupplyContext_t *ctx = PowerSupply_GetContext();
  TickType_t last_wake_time;

  (void)argument;
  s_power_task_handle = xTaskGetCurrentTaskHandle();
  last_wake_time = xTaskGetTickCount();

  for (;;)
  {
    PowerSupply_SetEnablePin(ctx->output_enable_request);
    (void)PowerSupply_RefreshMeasurements(ctx);
    ctx->loop_counter++;
    vTaskDelayUntil(&last_wake_time, pdMS_TO_TICKS(PowerSupply_GetPeriodMs(ctx)));
  }
}

void PowerSupply_NotifyGpioExti(uint16_t gpio_pin)
{
  BaseType_t higher_priority_task_woken = pdFALSE;
  PowerSupplyContext_t *ctx = PowerSupply_GetContext();

  if ((gpio_pin == ADC_RDY_Pin) && (s_power_task_handle != NULL))
  {
    ctx->adc_ready_irq_count++;
    vTaskNotifyGiveFromISR(s_power_task_handle, &higher_priority_task_woken);
    portYIELD_FROM_ISR(higher_priority_task_woken);
  }
}
