/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    eload_console.h
  * @brief   UART command console for the electronic load.
  ******************************************************************************
  */
/* USER CODE END Header */
#ifndef __ELOAD_CONSOLE_H__
#define __ELOAD_CONSOLE_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "electronic_load.h"
#include "usart.h"

void ELoadConsole_InitState(void);
void ELoadConsole_Init(void);
void ELoadConsole_Process(void);
void ELoadConsole_ProcessTelemetry(uint32_t elapsed_ms);
void ELoadConsole_HandleLine(char *line);

#ifdef __cplusplus
}
#endif

#endif /* __ELOAD_CONSOLE_H__ */
