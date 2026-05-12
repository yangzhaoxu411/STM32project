#ifndef UI_UART_LINK_H
#define UI_UART_LINK_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

#include <stdbool.h>
#include <stddef.h>

void UiUartLink_Init(UART_HandleTypeDef *huart);
bool UiUartLink_DequeueLine(char *line, size_t line_size);
bool UiUartLink_SendLine(const char *line);
void UiUartLink_RxCpltCallback(UART_HandleTypeDef *huart);
void UiUartLink_ErrorCallback(UART_HandleTypeDef *huart);

#ifdef __cplusplus
}
#endif

#endif
