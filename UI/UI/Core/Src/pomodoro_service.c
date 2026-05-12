#include "pomodoro_service.h"

typedef struct
{
  uint16_t duration_minutes;
  uint32_t remaining_seconds;
  uint32_t last_tick_ms;
  PomodoroState state;
  uint8_t alarm_active;
} PomodoroRuntime;

static PomodoroRuntime g_pomodoro;

static uint16_t PomodoroService_ClampMinutes(uint16_t minutes);
static void PomodoroService_UpdateBuzzer(uint8_t active);

void PomodoroService_Init(void)
{
  g_pomodoro.duration_minutes = 25U;
  g_pomodoro.remaining_seconds = 25U * 60U;
  g_pomodoro.last_tick_ms = HAL_GetTick();
  g_pomodoro.state = POMODORO_STATE_IDLE;
  g_pomodoro.alarm_active = 0U;

  PomodoroService_UpdateBuzzer(0U);
}

void PomodoroService_Task(void)
{
  uint32_t now;

  if (g_pomodoro.state != POMODORO_STATE_RUNNING)
  {
    return;
  }

  now = HAL_GetTick();
  while ((now - g_pomodoro.last_tick_ms) >= 1000U)
  {
    g_pomodoro.last_tick_ms += 1000U;

    if (g_pomodoro.remaining_seconds > 0U)
    {
      g_pomodoro.remaining_seconds--;
    }

    if (g_pomodoro.remaining_seconds == 0U)
    {
      g_pomodoro.state = POMODORO_STATE_FINISHED;
      g_pomodoro.alarm_active = 1U;
      PomodoroService_UpdateBuzzer(1U);
      break;
    }
  }
}

void PomodoroService_SetDurationMinutes(uint16_t minutes)
{
  g_pomodoro.duration_minutes = PomodoroService_ClampMinutes(minutes);
  g_pomodoro.remaining_seconds = (uint32_t)g_pomodoro.duration_minutes * 60U;
  g_pomodoro.state = POMODORO_STATE_IDLE;
  g_pomodoro.last_tick_ms = HAL_GetTick();
  PomodoroService_StopAlarm();
}

uint16_t PomodoroService_GetDurationMinutes(void)
{
  return g_pomodoro.duration_minutes;
}

uint32_t PomodoroService_GetRemainingSeconds(void)
{
  return g_pomodoro.remaining_seconds;
}

PomodoroState PomodoroService_GetState(void)
{
  return g_pomodoro.state;
}

uint8_t PomodoroService_IsAlarmActive(void)
{
  return g_pomodoro.alarm_active;
}

void PomodoroService_Start(void)
{
  if (g_pomodoro.remaining_seconds == 0U)
  {
    g_pomodoro.remaining_seconds = (uint32_t)g_pomodoro.duration_minutes * 60U;
  }

  PomodoroService_StopAlarm();
  g_pomodoro.state = POMODORO_STATE_RUNNING;
  g_pomodoro.last_tick_ms = HAL_GetTick();
}

void PomodoroService_Pause(void)
{
  if (g_pomodoro.state == POMODORO_STATE_RUNNING)
  {
    g_pomodoro.state = POMODORO_STATE_PAUSED;
  }
}

void PomodoroService_Reset(void)
{
  g_pomodoro.remaining_seconds = (uint32_t)g_pomodoro.duration_minutes * 60U;
  g_pomodoro.state = POMODORO_STATE_IDLE;
  g_pomodoro.last_tick_ms = HAL_GetTick();
  PomodoroService_StopAlarm();
}

void PomodoroService_StopAlarm(void)
{
  g_pomodoro.alarm_active = 0U;
  PomodoroService_UpdateBuzzer(0U);
}

static uint16_t PomodoroService_ClampMinutes(uint16_t minutes)
{
  if (minutes < 1U)
  {
    return 1U;
  }

  if (minutes > 180U)
  {
    return 180U;
  }

  return minutes;
}

static void PomodoroService_UpdateBuzzer(uint8_t active)
{
  HAL_GPIO_WritePin(BEEP_GPIO_Port,
                    BEEP_Pin,
                    (active != 0U) ? GPIO_PIN_SET : GPIO_PIN_RESET);
}
