#ifndef POMODORO_SERVICE_H
#define POMODORO_SERVICE_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

typedef enum
{
  POMODORO_STATE_IDLE = 0,
  POMODORO_STATE_RUNNING,
  POMODORO_STATE_PAUSED,
  POMODORO_STATE_FINISHED
} PomodoroState;

void PomodoroService_Init(void);
void PomodoroService_Task(void);
void PomodoroService_SetDurationMinutes(uint16_t minutes);
uint16_t PomodoroService_GetDurationMinutes(void);
uint32_t PomodoroService_GetRemainingSeconds(void);
PomodoroState PomodoroService_GetState(void);
uint8_t PomodoroService_IsAlarmActive(void);
void PomodoroService_Start(void);
void PomodoroService_Pause(void);
void PomodoroService_Reset(void);
void PomodoroService_StopAlarm(void);

#ifdef __cplusplus
}
#endif

#endif
