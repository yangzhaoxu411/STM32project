/* Includes ------------------------------------------------------------------*/
#include "pid.h"

static float PID_GetEffectiveDt(const PID_Controller_t *pid)
{
  if (pid->params.dt_s <= 0.0f)
  {
    return 0.001f;
  }

  return pid->params.dt_s;
}

static float PID_GetFilteredDerivative(const PID_Controller_t *pid, float raw_derivative)
{
  float alpha = PID_Clamp(pid->params.derivative_filter_alpha, 0.0f, 1.0f);

  return (alpha * raw_derivative) + ((1.0f - alpha) * pid->state.derivative);
}

float PID_Clamp(float value, float min_value, float max_value)
{
  if (value < min_value)
  {
    return min_value;
  }

  if (value > max_value)
  {
    return max_value;
  }

  return value;
}

void PID_Reset(PID_Controller_t *pid, float initial_output, float initial_measurement)
{
  float clamped_output;

  if (pid == NULL)
  {
    return;
  }

  clamped_output = PID_Clamp(initial_output, pid->params.output_min, pid->params.output_max);

  pid->state.setpoint = 0.0f;
  pid->state.measurement = initial_measurement;
  pid->state.error = 0.0f;
  pid->state.proportional = 0.0f;
  pid->state.integral = PID_Clamp(clamped_output, pid->params.integral_min, pid->params.integral_max);
  pid->state.derivative = 0.0f;
  pid->state.output = clamped_output;
  pid->state.unsaturated_output = clamped_output;
  pid->state.previous_measurement = initial_measurement;
  pid->state.initialized = 1U;
}

void PID_Track(PID_Controller_t *pid, float tracked_output, float setpoint, float measurement)
{
  float effective_error;
  float raw_derivative;
  float filtered_derivative;

  if (pid == NULL)
  {
    return;
  }

  effective_error = (float)pid->params.direction * (setpoint - measurement);
  raw_derivative = -((float)pid->params.direction) * pid->params.kd *
                   ((measurement - pid->state.previous_measurement) / PID_GetEffectiveDt(pid));
  filtered_derivative = PID_GetFilteredDerivative(pid, raw_derivative);

  pid->state.setpoint = setpoint;
  pid->state.measurement = measurement;
  pid->state.error = effective_error;
  pid->state.proportional = pid->params.kp * effective_error;
  pid->state.derivative = filtered_derivative;
  pid->state.integral = PID_Clamp(tracked_output - pid->state.proportional - filtered_derivative,
                                  pid->params.integral_min,
                                  pid->params.integral_max);
  pid->state.unsaturated_output = tracked_output;
  pid->state.output = PID_Clamp(tracked_output, pid->params.output_min, pid->params.output_max);
  pid->state.previous_measurement = measurement;
  pid->state.initialized = 1U;
}

float PID_Update(PID_Controller_t *pid, float setpoint, float measurement)
{
  float effective_error;
  float raw_derivative = 0.0f;
  float filtered_derivative = 0.0f;
  float next_integral;
  uint8_t freeze_integral = 0U;

  if (pid == NULL)
  {
    return 0.0f;
  }

  if (pid->state.initialized == 0U)
  {
    PID_Reset(pid, 0.0f, measurement);
  }

  effective_error = (float)pid->params.direction * (setpoint - measurement);

  raw_derivative = -((float)pid->params.direction) * pid->params.kd *
                   ((measurement - pid->state.previous_measurement) / PID_GetEffectiveDt(pid));
  filtered_derivative = PID_GetFilteredDerivative(pid, raw_derivative);

  next_integral = pid->state.integral + (pid->params.ki * effective_error * PID_GetEffectiveDt(pid));
  next_integral = PID_Clamp(next_integral, pid->params.integral_min, pid->params.integral_max);

  pid->state.setpoint = setpoint;
  pid->state.measurement = measurement;
  pid->state.error = effective_error;
  pid->state.proportional = pid->params.kp * effective_error;
  pid->state.derivative = filtered_derivative;

  pid->state.unsaturated_output = pid->state.proportional + next_integral + filtered_derivative;
  pid->state.output = PID_Clamp(pid->state.unsaturated_output, pid->params.output_min, pid->params.output_max);

  if (((pid->state.output >= pid->params.output_max) && (effective_error > 0.0f)) ||
      ((pid->state.output <= pid->params.output_min) && (effective_error < 0.0f)))
  {
    freeze_integral = 1U;
  }

  if (freeze_integral == 0U)
  {
    pid->state.integral = next_integral;
    pid->state.unsaturated_output = pid->state.proportional + pid->state.integral + filtered_derivative;
    pid->state.output = PID_Clamp(pid->state.unsaturated_output, pid->params.output_min, pid->params.output_max);
  }

  pid->state.previous_measurement = measurement;
  pid->state.initialized = 1U;

  return pid->state.output;
}
