/* Includes ------------------------------------------------------------------*/
#include "console_router.h"

#include "eload_console.h"

#include <ctype.h>

#define CONSOLE_ROUTER_RX_RING_SIZE  256U
#define CONSOLE_ROUTER_LINE_SIZE     128U

static uint8_t s_router_rx_byte = 0U;
static uint8_t s_router_rx_ring[CONSOLE_ROUTER_RX_RING_SIZE];
static volatile uint16_t s_router_rx_head = 0U;
static volatile uint16_t s_router_rx_tail = 0U;
static char s_router_line[CONSOLE_ROUTER_LINE_SIZE];
static uint16_t s_router_line_length = 0U;
static uint8_t s_router_initialized = 0U;
static uint8_t s_router_processing = 0U;
static volatile uint8_t s_router_drop_until_eol = 0U;
static volatile uint8_t s_router_skip_lf = 0U;
static volatile uint8_t s_router_overflow_notice_pending = 0U;

static void ConsoleRouter_IncrementOverflowCounters(void)
{
  g_electronic_load.console_rx_overflow_count++;
}

static void ConsoleRouter_BeginDrop(void)
{
  if (s_router_drop_until_eol != 0U)
  {
    return;
  }

  s_router_drop_until_eol = 1U;
  s_router_skip_lf = 0U;
  s_router_line_length = 0U;
  s_router_overflow_notice_pending = 1U;
}

static void ConsoleRouter_WriteByte(uint8_t byte)
{
  (void)HAL_UART_Transmit(&huart1, &byte, 1U, 20U);
}

static void ConsoleRouter_ResetLine(void)
{
  s_router_line_length = 0U;
}

static void ConsoleRouter_DispatchLine(char *line)
{
  ELoadConsole_HandleLine(line);
}

static void ConsoleRouter_QueueByte(uint8_t byte)
{
  uint16_t next_head;

  next_head = (uint16_t)((s_router_rx_head + 1U) % CONSOLE_ROUTER_RX_RING_SIZE);
  if (next_head != s_router_rx_tail)
  {
    s_router_rx_ring[s_router_rx_head] = byte;
    s_router_rx_head = next_head;
  }
  else
  {
    ConsoleRouter_IncrementOverflowCounters();
    ConsoleRouter_BeginDrop();
  }
}

void ConsoleRouter_Init(void)
{
  if (s_router_initialized != 0U)
  {
    return;
  }

  s_router_initialized = 1U;
  s_router_rx_head = 0U;
  s_router_rx_tail = 0U;
  ConsoleRouter_ResetLine();
  s_router_drop_until_eol = 0U;
  s_router_skip_lf = 0U;
  s_router_overflow_notice_pending = 0U;
  (void)HAL_UART_Receive_IT(&huart1, &s_router_rx_byte, 1U);
}

void ConsoleRouter_Process(void)
{
  uint8_t byte;

  if (s_router_initialized == 0U)
  {
    return;
  }

  __disable_irq();
  if (s_router_processing != 0U)
  {
    __enable_irq();
    return;
  }
  s_router_processing = 1U;
  __enable_irq();

  while (1)
  {
    __disable_irq();
    if (s_router_rx_tail == s_router_rx_head)
    {
      s_router_processing = 0U;
      __enable_irq();
      break;
    }

    byte = s_router_rx_ring[s_router_rx_tail];
    s_router_rx_tail = (uint16_t)((s_router_rx_tail + 1U) % CONSOLE_ROUTER_RX_RING_SIZE);
    __enable_irq();

    if (s_router_drop_until_eol != 0U)
    {
      if (s_router_overflow_notice_pending != 0U)
      {
        s_router_overflow_notice_pending = 0U;
        (void)HAL_UART_Transmit(&huart1, (uint8_t *)"ERR line too long\r\n", 19U, 100U);
      }

      if (s_router_skip_lf != 0U)
      {
        if (byte == '\n')
        {
          s_router_skip_lf = 0U;
        }
        continue;
      }

      if (byte == '\r')
      {
        s_router_drop_until_eol = 0U;
        s_router_skip_lf = 1U;
      }
      else if (byte == '\n')
      {
        s_router_drop_until_eol = 0U;
      }
      continue;
    }

    if ((byte == '\r') || (byte == '\n'))
    {
      if ((byte == '\n') && (s_router_skip_lf != 0U))
      {
        s_router_skip_lf = 0U;
        continue;
      }

      s_router_skip_lf = (byte == '\r') ? 1U : 0U;
      ConsoleRouter_WriteByte('\r');
      ConsoleRouter_WriteByte('\n');

      if (s_router_line_length > 0U)
      {
        s_router_line[s_router_line_length] = '\0';
        ConsoleRouter_DispatchLine(s_router_line);
        ConsoleRouter_ResetLine();
      }
      continue;
    }

    s_router_skip_lf = 0U;

    if ((byte == '\b') || (byte == 0x7FU))
    {
      if (s_router_line_length > 0U)
      {
        ConsoleRouter_WriteByte('\b');
        ConsoleRouter_WriteByte(' ');
        ConsoleRouter_WriteByte('\b');
        s_router_line_length--;
      }
      continue;
    }

    if (isprint((int)byte) != 0)
    {
      if (s_router_line_length < (CONSOLE_ROUTER_LINE_SIZE - 1U))
      {
        ConsoleRouter_WriteByte(byte);
        s_router_line[s_router_line_length++] = (char)byte;
      }
      else
      {
        ConsoleRouter_BeginDrop();
        if (s_router_overflow_notice_pending != 0U)
        {
          s_router_overflow_notice_pending = 0U;
          (void)HAL_UART_Transmit(&huart1, (uint8_t *)"ERR line too long\r\n", 19U, 100U);
        }
      }
    }
  }
}

void ConsoleRouter_RxCpltCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance != USART1)
  {
    return;
  }

  ConsoleRouter_QueueByte(s_router_rx_byte);
  (void)HAL_UART_Receive_IT(&huart1, &s_router_rx_byte, 1U);
}

void ConsoleRouter_ErrorCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance != USART1)
  {
    return;
  }

  __HAL_UART_CLEAR_OREFLAG(huart);
  (void)HAL_UART_Receive_IT(&huart1, &s_router_rx_byte, 1U);
}
