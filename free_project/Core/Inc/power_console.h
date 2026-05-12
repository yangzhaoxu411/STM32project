/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    power_console.h
  * @brief   UART command console for live tuning and fault handling.
  ******************************************************************************
  */
/* USER CODE END Header */
#ifndef __POWER_CONSOLE_H__
#define __POWER_CONSOLE_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "power_supply.h"
#include "usart.h"

void PowerConsole_InitState(void);
void PowerConsole_Init(void);
void PowerConsole_Process(void);
void PowerConsole_HandleLine(char *line);

#ifdef __cplusplus
}
#endif

#endif /* __POWER_CONSOLE_H__ */
