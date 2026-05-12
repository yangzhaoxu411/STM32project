/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    pid.h
  * @brief   Generic PID control framework with live-tunable parameters.
  ******************************************************************************
  */
/* USER CODE END Header */
#ifndef __PID_H__
#define __PID_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

typedef enum
{
  PID_DIRECTION_DIRECT = 1,
  PID_DIRECTION_REVERSE = -1
} PID_Direction_t;

typedef struct
{
  float kp;
  float ki;
  float kd;
  float dt_s;
  float output_min;
  float output_max;
  float integral_min;
  float integral_max;
  float derivative_filter_alpha;
  int8_t direction;
} PID_Params_t;

typedef struct
{
  float setpoint;
  float measurement;
  float error;
  float proportional;
  float integral;
  float derivative;
  float output;
  float unsaturated_output;
  float previous_measurement;
  uint8_t initialized;
} PID_State_t;

typedef struct
{
  PID_Params_t params;
  PID_State_t state;
} PID_Controller_t;

float PID_Clamp(float value, float min_value, float max_value);
void PID_Reset(PID_Controller_t *pid, float initial_output, float initial_measurement);
void PID_Track(PID_Controller_t *pid, float tracked_output, float setpoint, float measurement);
float PID_Update(PID_Controller_t *pid, float setpoint, float measurement);

#ifdef __cplusplus
}
#endif

#endif /* __PID_H__ */
