#ifndef __CONSOLE_ROUTER_H__
#define __CONSOLE_ROUTER_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "usart.h"

void ConsoleRouter_Init(void);
void ConsoleRouter_Process(void);
void ConsoleRouter_RxCpltCallback(UART_HandleTypeDef *huart);
void ConsoleRouter_ErrorCallback(UART_HandleTypeDef *huart);

#ifdef __cplusplus
}
#endif

#endif /* __CONSOLE_ROUTER_H__ */
