/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    power_supply.h
  * @brief   Adjustable power-supply control task and live tuning interface.
  ******************************************************************************
  */
/* USER CODE END Header */
#ifndef __POWER_SUPPLY_H__
#define __POWER_SUPPLY_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "ads1115.h"
#include "mcp4725.h"
#include "pid.h"

typedef enum
{
  POWER_SUPPLY_MODE_CV = 0U,
  POWER_SUPPLY_MODE_CC = 1U,
  POWER_SUPPLY_MODE_CV_CC_AUTO = 2U
} PowerSupplyMode_t;

typedef enum
{
  POWER_SUPPLY_FAULT_NONE = 0U,
  POWER_SUPPLY_FAULT_ADC_TIMEOUT = 1U,
  POWER_SUPPLY_FAULT_I2C = 2U,
  POWER_SUPPLY_FAULT_OCP = 3U,
  POWER_SUPPLY_FAULT_OVP = 4U
} PowerSupplyFault_t;

typedef struct
{
  uint8_t output_enable_request;
  uint8_t control_enable;
  uint8_t manual_dac_override;
  uint8_t measurement_valid;
  uint8_t protection_enable;
  uint8_t fault_latched;
  uint8_t clear_fault_request;
  uint8_t reserved0;
  uint32_t requested_mode;
  uint32_t active_mode;
  uint32_t fault_code;
  uint32_t last_hal_status;
  uint32_t loop_counter;
  uint32_t adc_ready_irq_count;
  uint32_t adc_timeout_count;
  uint32_t i2c_error_count;
  uint32_t console_rx_overflow_count;
  uint32_t fault_latch_count;
  uint32_t ocp_trip_count;
  uint32_t ovp_trip_count;
  uint32_t consecutive_adc_failures;
  uint32_t consecutive_i2c_failures;
  uint32_t control_period_ms;
  uint32_t adc_timeout_ms;
  uint32_t adc_fail_limit;
  uint32_t i2c_fail_limit;
  float target_voltage_v;
  float target_current_a;
  float current_limit_a;
  float measured_voltage_v;
  float measured_voltage_raw_v;
  float measured_current_a;
  float measured_current_raw_a;
  float sensed_voltage_input_v;
  float sensed_current_input_v;
  float last_trip_voltage_v;
  float last_trip_current_a;
  float voltage_divider_ratio;
  float current_shunt_ohm;
  float current_amplifier_gain;
  float voltage_calibration_gain;
  float voltage_calibration_offset_v;
  float current_calibration_gain;
  float current_calibration_offset_a;
  float cv_map_gain;
  float cv_map_offset_v;
  float cv_mapped_dac_v;
  float cc_pid_trim_v;
  float dac_min_voltage_v;
  float dac_max_voltage_v;
  float dac_safe_voltage_v;
  float dac_command_voltage_v;
  float cv_loop_output_v;
  float cc_loop_output_v;
  float manual_dac_voltage_v;
  float ocp_trip_current_a;
  float ovp_trip_voltage_v;
  uint16_t dac_code;
  int16_t raw_voltage_code;
  int16_t raw_current_code;
  PID_Controller_t voltage_pid;
  PID_Controller_t current_pid;
} PowerSupplyContext_t;

extern volatile PowerSupplyContext_t g_power_supply;

void PowerSupply_Init(void);
void PowerSupply_Task(void const *argument);
void PowerSupply_NotifyGpioExti(uint16_t gpio_pin);
HAL_StatusTypeDef PowerSupply_SetDacVoltage(float dac_voltage_v);
void PowerSupply_SetOutputEnable(uint8_t enable);

#ifdef __cplusplus
}
#endif

#endif /* __POWER_SUPPLY_H__ */
