/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    electronic_load.h
  * @brief   Electronic load control task and live tuning interface.
  ******************************************************************************
  */
/* USER CODE END Header */
#ifndef __ELECTRONIC_LOAD_H__
#define __ELECTRONIC_LOAD_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "ads1115.h"
#include "mcp4725.h"
#include "pid.h"

typedef enum
{
  ELECTRONIC_LOAD_MODE_CC = 0U,
  ELECTRONIC_LOAD_MODE_CR = 1U,
  ELECTRONIC_LOAD_MODE_CP = 2U
} ElectronicLoadMode_t;

typedef enum
{
  ELECTRONIC_LOAD_FAULT_NONE = 0U,
  ELECTRONIC_LOAD_FAULT_ADC_TIMEOUT = 1U,
  ELECTRONIC_LOAD_FAULT_I2C = 2U,
  ELECTRONIC_LOAD_FAULT_OCP = 3U,
  ELECTRONIC_LOAD_FAULT_OVP = 4U,
  ELECTRONIC_LOAD_FAULT_OTP = 5U
} ElectronicLoadFault_t;

typedef struct
{
  uint8_t output_enable_request;
  uint8_t control_enable;
  uint8_t manual_dac_override;
  uint8_t measurement_valid;
  uint8_t resistance_measurement_valid;
  uint8_t filtered_resistance_valid;
  uint8_t cr_deadband_active;
  uint8_t protection_enable;
  uint8_t fault_latched;
  uint8_t clear_fault_request;
  uint8_t fan_auto_enable;
  uint32_t requested_mode;
  uint32_t active_mode;
  uint32_t fault_code;
  uint32_t last_hal_status;
  uint32_t loop_counter;
  uint32_t adc_ready_irq_count;
  uint32_t adc_timeout_count;
  uint32_t i2c_error_count;
  uint32_t fault_latch_count;
  uint32_t ocp_trip_count;
  uint32_t ovp_trip_count;
  uint32_t otp_trip_count;
  uint32_t console_rx_overflow_count;
  uint32_t fan_pulse_count;
  uint32_t fan_rpm;
  uint32_t fan_pulses_per_revolution;
  uint32_t fan_sample_period_ms;
  uint32_t fan_sample_elapsed_ms;
  uint32_t consecutive_adc_failures;
  uint32_t consecutive_i2c_failures;
  uint32_t control_period_ms;
  uint32_t adc_timeout_ms;
  uint32_t adc_fail_limit;
  uint32_t i2c_fail_limit;
  float target_current_a;
  float target_power_w;
  float target_resistance_ohm;
  float commanded_current_a;
  float measured_current_raw_a;
  float measured_current_a;
  float measured_voltage_raw_v;
  float measured_voltage_v;
  float measured_power_w;
  float measured_resistance_raw_ohm;
  float measured_resistance_ohm;
  float filtered_resistance_ohm;
  float measured_temp_c;
  float sensed_current_input_v;
  float sensed_voltage_input_v;
  float ntc_pullup_ohm;
  float ntc_nominal_ohm;
  float ntc_beta;
  float ntc_nominal_temp_c;
  float current_shunt_ohm;
  float current_amplifier_gain;
  float current_calibration_gain;
  float current_calibration_offset_a;
  float voltage_divider_ratio;
  float voltage_calibration_gain;
  float voltage_calibration_offset_v;
  float resistance_measurement_min_current_a;
  float cr_resistance_filter_alpha;
  float cr_resistance_deadband_ohm;
  float cr_pid_trim_limit_a;
  float cp_pid_trim_limit_a;
  float current_command_min_a;
  float current_command_max_a;
  float current_setpoint_gain_v_per_a;
  float current_setpoint_offset_v;
  float dac_min_voltage_v;
  float dac_max_voltage_v;
  float dac_safe_voltage_v;
  float dac_command_voltage_v;
  float load_command_voltage_v;
  float cr_feedforward_current_a;
  float cp_feedforward_current_a;
  float cr_pid_trim_current_a;
  float cp_pid_trim_current_a;
  float manual_dac_voltage_v;
  float over_current_trip_a;
  float over_voltage_trip_v;
  float over_temp_trip_c;
  float fan_manual_duty_pct;
  float fan_current_duty_pct;
  float fan_min_duty_pct;
  float fan_max_duty_pct;
  float fan_temp_min_c;
  float fan_temp_max_c;
  float last_trip_voltage_v;
  float last_trip_current_a;
  float last_trip_temp_c;
  uint16_t dac_code;
  uint16_t raw_temp_adc;
  int16_t raw_current_code;
  int16_t raw_voltage_code;
  PID_Controller_t cr_pid;
  PID_Controller_t cp_pid;
} ElectronicLoadContext_t;

extern volatile ElectronicLoadContext_t g_electronic_load;

void ElectronicLoad_Init(void);
void ElectronicLoad_Task(void const *argument);
void ElectronicLoad_NotifyGpioExti(uint16_t gpio_pin);

#ifdef __cplusplus
}
#endif

#endif /* __ELECTRONIC_LOAD_H__ */
