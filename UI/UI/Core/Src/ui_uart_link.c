#include "ui_uart_link.h"

#include <string.h>

#define UI_UART_RX_LINE_MAX      160U
#define UI_UART_RX_QUEUE_DEPTH   4U
#define UI_UART_TX_TIMEOUT_MS    50U

static UART_HandleTypeDef *g_ui_uart;
static uint8_t g_rx_byte;
static char g_rx_build_buffer[UI_UART_RX_LINE_MAX];
static uint16_t g_rx_build_length;
static char g_rx_queue[UI_UART_RX_QUEUE_DEPTH][UI_UART_RX_LINE_MAX];
static uint8_t g_rx_queue_head;
static uint8_t g_rx_queue_tail;
static uint8_t g_rx_queue_count;

static void UiUartLink_StartReceive(void);
static void UiUartLink_QueueLine(void);

void UiUartLink_Init(UART_HandleTypeDef *huart)
{
    g_ui_uart = huart;
    g_rx_build_length = 0U;
    g_rx_queue_head = 0U;
    g_rx_queue_tail = 0U;
    g_rx_queue_count = 0U;
    memset(g_rx_build_buffer, 0, sizeof(g_rx_build_buffer));
    memset(g_rx_queue, 0, sizeof(g_rx_queue));
    UiUartLink_StartReceive();
}

bool UiUartLink_DequeueLine(char *line, size_t line_size)
{
    if ((line == NULL) || (line_size == 0U) || (g_rx_queue_count == 0U))
    {
        return false;
    }

    strncpy(line, g_rx_queue[g_rx_queue_tail], line_size - 1U);
    line[line_size - 1U] = '\0';
    g_rx_queue[g_rx_queue_tail][0] = '\0';
    g_rx_queue_tail = (uint8_t)((g_rx_queue_tail + 1U) % UI_UART_RX_QUEUE_DEPTH);
    g_rx_queue_count--;
    return true;
}

bool UiUartLink_SendLine(const char *line)
{
    char frame[UI_UART_RX_LINE_MAX + 4U];
    size_t line_length;
    size_t frame_length;

    if ((g_ui_uart == NULL) || (line == NULL))
    {
        return false;
    }

    line_length = strlen(line);
    if (line_length > (sizeof(frame) - 3U))
    {
        line_length = sizeof(frame) - 3U;
    }

    memcpy(frame, line, line_length);
    frame[line_length] = '\r';
    frame[line_length + 1U] = '\n';
    frame[line_length + 2U] = '\0';
    frame_length = line_length + 2U;

    return (HAL_UART_Transmit(g_ui_uart,
                              (uint8_t *)frame,
                              (uint16_t)frame_length,
                              UI_UART_TX_TIMEOUT_MS) == HAL_OK);
}

void UiUartLink_RxCpltCallback(UART_HandleTypeDef *huart)
{
    char ch;

    if ((g_ui_uart == NULL) || (huart != g_ui_uart))
    {
        return;
    }

    ch = (char)g_rx_byte;
    if (ch == '\r')
    {
        UiUartLink_StartReceive();
        return;
    }

    if (ch == '\n')
    {
        UiUartLink_QueueLine();
        UiUartLink_StartReceive();
        return;
    }

    if (g_rx_build_length < (UI_UART_RX_LINE_MAX - 1U))
    {
        g_rx_build_buffer[g_rx_build_length++] = ch;
        g_rx_build_buffer[g_rx_build_length] = '\0';
    }
    else
    {
        g_rx_build_length = 0U;
        g_rx_build_buffer[0] = '\0';
    }

    UiUartLink_StartReceive();
}

void UiUartLink_ErrorCallback(UART_HandleTypeDef *huart)
{
    if ((g_ui_uart == NULL) || (huart != g_ui_uart))
    {
        return;
    }

    __HAL_UART_CLEAR_PEFLAG(g_ui_uart);
    HAL_UART_AbortReceive(g_ui_uart);
    UiUartLink_StartReceive();
}

static void UiUartLink_StartReceive(void)
{
    if (g_ui_uart == NULL)
    {
        return;
    }

    HAL_UART_Receive_IT(g_ui_uart, &g_rx_byte, 1U);
}

static void UiUartLink_QueueLine(void)
{
    if (g_rx_build_length == 0U)
    {
        return;
    }

    if (g_rx_queue_count < UI_UART_RX_QUEUE_DEPTH)
    {
        strncpy(g_rx_queue[g_rx_queue_head], g_rx_build_buffer, UI_UART_RX_LINE_MAX - 1U);
        g_rx_queue[g_rx_queue_head][UI_UART_RX_LINE_MAX - 1U] = '\0';
        g_rx_queue_head = (uint8_t)((g_rx_queue_head + 1U) % UI_UART_RX_QUEUE_DEPTH);
        g_rx_queue_count++;
    }

    g_rx_build_length = 0U;
    g_rx_build_buffer[0] = '\0';
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    UiUartLink_RxCpltCallback(huart);
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    UiUartLink_ErrorCallback(huart);
}
