#include "power_link_service.h"

#include "MyIIC.h"
#include "esp01_hal_driver.h"
#include "power_link_debug.h"
#include "signal_wave_service.h"
#include "usart.h"

#include <stdio.h>
#include <string.h>

#define POWER_LINK_SCREEN_PUSH_RETRY_MS       1500UL
#define POWER_LINK_STATUS_RETRY_INTERVAL_MS   3000UL
#define POWER_LINK_STATUS_REFRESH_INTERVAL_MS 60000UL
#define POWER_LINK_SCREEN_CLOCK_RESYNC_MS     30000UL
#define POWER_LINK_SCREEN_PUSH_GUARD_AFTER_CTRL_MS 250UL
#define POWER_LINK_SCREEN_CTRL_WAIT_MS        20U
#define POWER_LINK_SCREEN_IIC_DELAY_US        40U
#define POWER_LINK_SCREEN_IIC_TIMEOUT_MS      50U
#define POWER_LINK_SCREEN_CTRL_IRQ_PRIO       0U
#define POWER_LINK_SCREEN_CTRL_IRQ_SUBPRIO    1U

typedef struct
{
    volatile uint8_t active;
    volatile uint8_t matched;
    volatile uint8_t address_phase;
    volatile uint8_t ack_in_progress;
    volatile uint8_t ack_clock_started;
    volatile uint8_t ack_low;
    volatile uint8_t current_byte;
    volatile uint16_t bit_count;
    volatile uint16_t byte_index;
    uint8_t buffer[sizeof(ScreenControlPacket)];
} PowerLinkScreenCtrlRxState;

static ESP01_Handle g_power_link_esp01;
static MyIIC_HandleTypeDef g_power_link_iic =
    MYIIC_HANDLE_DEFAULT(GPIOD, GPIO_PIN_5, GPIOD, GPIO_PIN_6);
static ScreenSyncPacket g_screen_packet;
static ScreenControlPacket g_last_control_packet;
static ScreenControlPacket g_last_ui_snapshot;
static uint8_t g_screen_packet_ready = 0U;
static uint8_t g_screen_packet_dirty = 0U;
static uint8_t g_control_packet_pending = 0U;
static uint8_t g_last_ui_snapshot_ready = 0U;
static uint32_t g_screen_packet_sequence = 0U;
static uint32_t g_last_screen_push_tick = 0U;
static uint32_t g_last_status_query_tick = 0U;
static uint32_t g_last_control_sequence = 0U;
static uint32_t g_last_control_rx_tick = 0U;
static volatile uint8_t g_screen_ctrl_irq_packet_ready = 0U;
static volatile uint8_t g_screen_ctrl_master_active = 0U;
static ScreenControlPacket g_screen_ctrl_irq_packet;
static PowerLinkScreenCtrlRxState g_screen_ctrl_rx;

volatile uint32_t g_power_link_ctrl_poll_count = 0U;
volatile uint32_t g_power_link_ctrl_rx_count = 0U;
volatile uint32_t g_power_link_ctrl_validate_fail_count = 0U;
volatile uint32_t g_power_link_ctrl_duplicate_count = 0U;
volatile uint32_t g_power_link_ctrl_last_sequence_seen = 0U;
volatile uint32_t g_power_link_ctrl_last_status = 0U;
volatile uint32_t g_power_link_ctrl_start_irq_count = 0U;
volatile uint32_t g_power_link_ctrl_stop_irq_count = 0U;
volatile uint32_t g_power_link_ctrl_scl_irq_count = 0U;
volatile uint32_t g_power_link_ctrl_last_signal_type = 0U;
volatile uint32_t g_power_link_ctrl_last_signal_enabled = 0U;
volatile uint32_t g_power_link_ctrl_last_frequency_hz = 0U;

static uint8_t PowerLink_IsDigit(char ch);
static void PowerLink_ConfigEspUart(void);
static void PowerLink_ConfigScreenIic(void);
static void PowerLink_ScreenCtrlReceiverReset(void);
static void PowerLink_ScreenCtrlHandleStart(void);
static void PowerLink_ScreenCtrlHandleStop(void);
static void PowerLink_ScreenCtrlHandleSclRising(void);
static void PowerLink_ScreenCtrlHandleSclFalling(void);
static uint8_t PowerLink_ParseUint2(const char *text, uint8_t *value);
static uint8_t PowerLink_ParseUint4(const char *text, uint16_t *value);
static uint8_t PowerLink_ParseWeatherDateTime(const ESP01_WeatherState *weather,
                                              ScreenSyncPacket *packet);
static uint8_t PowerLink_ScreenPacketEqualExceptClock(const ScreenSyncPacket *lhs,
                                                      const ScreenSyncPacket *rhs);
static void PowerLink_RequestStatus(void);
static void PowerLink_UpdateScreenPacket(const ESP01_State *state);
static HAL_StatusTypeDef PowerLink_PushScreenPacket(void);
static void PowerLink_ProcessScreenControl(void);
static uint8_t PowerLink_BuildButtonMask(const ESP01_ButtonState *buttons);
static uint8_t PowerLink_CopyAsciiText(char *dst, size_t dst_size, const char *src);
static void PowerLink_HandleUiActions(const ScreenControlPacket *packet);
static void PowerLink_PublishDeviceSnapshot(const ScreenControlPacket *packet);
static void PowerLink_FormatCenti(char *buffer, size_t buffer_size, uint16_t value);
static void PowerLink_FormatDeci(char *buffer, size_t buffer_size, uint16_t value);
static void PowerLink_OnLine(ESP01_Handle *ctx, const char *line);
static void PowerLink_OnAck(ESP01_Handle *ctx, const char *command);
static void PowerLink_OnError(ESP01_Handle *ctx,
                              const char *group,
                              const char *reason,
                              const char *detail);
static void PowerLink_OnWarn(ESP01_Handle *ctx,
                             const char *group,
                             const char *reason,
                             const char *detail);
static void PowerLink_OnStateChanged(ESP01_Handle *ctx);

void PowerLinkService_Init(void)
{
    ESP01_Callbacks callbacks;

    memset(&callbacks, 0, sizeof(callbacks));
    callbacks.on_line = PowerLink_OnLine;
    callbacks.on_ack = PowerLink_OnAck;
    callbacks.on_error = PowerLink_OnError;
    callbacks.on_warn = PowerLink_OnWarn;
    callbacks.on_state_changed = PowerLink_OnStateChanged;

    PowerLinkDebug_Init();
    ScreenSync_InitPacket(&g_screen_packet);
    memset(&g_last_control_packet, 0, sizeof(g_last_control_packet));
    ScreenControl_InitPacket(&g_last_ui_snapshot);
    g_screen_packet_ready = 0U;
    g_screen_packet_dirty = 0U;
    g_control_packet_pending = 0U;
    g_last_ui_snapshot_ready = 0U;
    g_screen_packet_sequence = 0U;
    g_last_screen_push_tick = 0U;
    g_last_status_query_tick = 0U;
    g_last_control_sequence = 0U;
    g_last_control_rx_tick = 0U;
    g_screen_ctrl_irq_packet_ready = 0U;
    g_screen_ctrl_master_active = 0U;
    memset(&g_screen_ctrl_irq_packet, 0, sizeof(g_screen_ctrl_irq_packet));
    memset(&g_screen_ctrl_rx, 0, sizeof(g_screen_ctrl_rx));
    g_power_link_ctrl_poll_count = 0U;
    g_power_link_ctrl_rx_count = 0U;
    g_power_link_ctrl_validate_fail_count = 0U;
    g_power_link_ctrl_duplicate_count = 0U;
    g_power_link_ctrl_last_sequence_seen = 0U;
    g_power_link_ctrl_last_status = (uint32_t)HAL_OK;
    g_power_link_ctrl_start_irq_count = 0U;
    g_power_link_ctrl_stop_irq_count = 0U;
    g_power_link_ctrl_scl_irq_count = 0U;
    g_power_link_ctrl_last_signal_type = 0U;
    g_power_link_ctrl_last_signal_enabled = 0U;
    g_power_link_ctrl_last_frequency_hz = 0U;

    PowerLink_ConfigEspUart();
    PowerLink_ConfigScreenIic();
    ESP01_Init(&g_power_link_esp01, &huart2);
    ESP01_SetCallbacks(&g_power_link_esp01, &callbacks);

    if (ESP01_StartReceiveIT(&g_power_link_esp01) != HAL_OK)
    {
        Error_Handler();
    }

    PowerLink_RequestStatus();
}

void PowerLinkService_Task(void)
{
    uint32_t now;
    uint32_t query_interval;

    PowerLink_ProcessScreenControl();
    ESP01_Task(&g_power_link_esp01);
    PowerLink_ProcessScreenControl();

    now = HAL_GetTick();
    query_interval = (g_screen_packet_ready != 0U) ?
                     POWER_LINK_STATUS_REFRESH_INTERVAL_MS :
                     POWER_LINK_STATUS_RETRY_INTERVAL_MS;

    if ((now - g_last_status_query_tick) >= query_interval)
    {
        PowerLink_RequestStatus();
    }

    if ((g_screen_packet_ready != 0U) &&
        (g_screen_packet_dirty != 0U) &&
        ((now - g_last_control_rx_tick) >= POWER_LINK_SCREEN_PUSH_GUARD_AFTER_CTRL_MS) &&
        ((now - g_last_screen_push_tick) >= POWER_LINK_SCREEN_PUSH_RETRY_MS))
    {
        g_last_screen_push_tick = now;
        if (PowerLink_PushScreenPacket() == HAL_OK)
        {
            g_screen_packet_dirty = 0U;
        }
    }
}

uint8_t PowerLinkService_PopControlPacket(ScreenControlPacket *packet)
{
    if (g_control_packet_pending == 0U)
    {
        return 0U;
    }

    if (packet != NULL)
    {
        *packet = g_last_control_packet;
    }

    g_control_packet_pending = 0U;
    return 1U;
}

void PowerLinkService_OnSoftIicExti(uint16_t gpio_pin)
{
    uint32_t idr;

    if (g_screen_ctrl_master_active != 0U)
    {
        return;
    }

    idr = GPIOD->IDR;

    if (gpio_pin == GPIO_PIN_6)
    {
        if ((idr & GPIO_PIN_5) != 0U)
        {
            if ((idr & GPIO_PIN_6) == 0U)
            {
                PowerLink_ScreenCtrlHandleStart();
            }
            else
            {
                PowerLink_ScreenCtrlHandleStop();
            }
        }
        return;
    }

    if (gpio_pin == GPIO_PIN_5)
    {
        if ((idr & GPIO_PIN_5) != 0U)
        {
            PowerLink_ScreenCtrlHandleSclRising();
        }
        else
        {
            PowerLink_ScreenCtrlHandleSclFalling();
        }
    }
}

void USART2_IRQHandler(void)
{
    /* Capture raw UART flags before HAL clears RXNE/FE/NE/ORE during handling. */
    PowerLinkDebug_OnUartIrq((uint32_t)READ_REG(huart2.Instance->SR),
                             (uint32_t)READ_REG(huart2.Instance->CR1),
                             (uint32_t)READ_REG(huart2.Instance->CR3));
    HAL_UART_IRQHandler(&huart2);
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if ((huart != NULL) && (huart == g_power_link_esp01.huart))
    {
        /* Record raw byte reception first, then let the ESP01 driver assemble lines. */
        PowerLinkDebug_OnRxByte(g_power_link_esp01.rx_byte);
    }

    ESP01_RxCpltCallback(&g_power_link_esp01, huart);
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    HAL_StatusTypeDef restart_status;
    uint32_t status_register;
    uint8_t needs_restart;

    if ((huart == NULL) || (huart != g_power_link_esp01.huart))
    {
        return;
    }

    status_register = (uint32_t)READ_REG(huart->Instance->SR);
    PowerLinkDebug_OnUartError(huart->ErrorCode);

    /* FE/NE are recoverable in HAL interrupt mode; forcing AbortReceive here
       breaks line assembly. Only restart when a real overrun blocks reception. */
    needs_restart = (uint8_t)((((uint32_t)huart->ErrorCode & HAL_UART_ERROR_ORE) != 0U) ||
                              ((status_register & USART_SR_ORE) != 0U));
    if (needs_restart == 0U)
    {
        return;
    }

    (void)HAL_UART_AbortReceive(huart);
    restart_status = ESP01_StartReceiveIT(&g_power_link_esp01);
    PowerLinkDebug_OnReceiveRestart(restart_status);
}

static uint8_t PowerLink_IsDigit(char ch)
{
    return (uint8_t)((ch >= '0') && (ch <= '9'));
}

static void PowerLink_ScreenCtrlReceiverReset(void)
{
    g_screen_ctrl_rx.active = 0U;
    g_screen_ctrl_rx.matched = 0U;
    g_screen_ctrl_rx.address_phase = 1U;
    g_screen_ctrl_rx.ack_in_progress = 0U;
    g_screen_ctrl_rx.ack_clock_started = 0U;
    g_screen_ctrl_rx.ack_low = 0U;
    g_screen_ctrl_rx.current_byte = 0U;
    g_screen_ctrl_rx.bit_count = 0U;
    g_screen_ctrl_rx.byte_index = 0U;
}

static void PowerLink_ScreenCtrlHandleStart(void)
{
    if (g_screen_ctrl_master_active != 0U)
    {
        return;
    }

    g_power_link_ctrl_start_irq_count++;
    PowerLink_ScreenCtrlReceiverReset();
    g_screen_ctrl_rx.active = 1U;
}

static void PowerLink_ScreenCtrlHandleStop(void)
{
    if (g_screen_ctrl_rx.active == 0U)
    {
        return;
    }

    g_power_link_ctrl_stop_irq_count++;

    if ((g_screen_ctrl_rx.matched != 0U) &&
        (g_screen_ctrl_rx.address_phase == 0U) &&
        (g_screen_ctrl_rx.byte_index == (uint16_t)sizeof(ScreenControlPacket)) &&
        (g_screen_ctrl_irq_packet_ready == 0U))
    {
        memcpy((void *)&g_screen_ctrl_irq_packet,
               (const void *)g_screen_ctrl_rx.buffer,
               sizeof(g_screen_ctrl_irq_packet));
        g_screen_ctrl_irq_packet_ready = 1U;
    }

    PowerLink_ScreenCtrlReceiverReset();
}

static void PowerLink_ScreenCtrlHandleSclRising(void)
{
    uint8_t sda_high;

    if (g_screen_ctrl_rx.active == 0U)
    {
        return;
    }

    g_power_link_ctrl_scl_irq_count++;

    if (g_screen_ctrl_rx.ack_in_progress != 0U)
    {
        g_screen_ctrl_rx.ack_clock_started = 1U;
        return;
    }

    if ((g_screen_ctrl_rx.address_phase == 0U) && (g_screen_ctrl_rx.matched == 0U))
    {
        return;
    }

    sda_high = (uint8_t)((HAL_GPIO_ReadPin(GPIOD, GPIO_PIN_6) == GPIO_PIN_SET) ? 1U : 0U);
    g_screen_ctrl_rx.current_byte = (uint8_t)((g_screen_ctrl_rx.current_byte << 1U) | sda_high);
    g_screen_ctrl_rx.bit_count++;

    if (g_screen_ctrl_rx.bit_count >= 8U)
    {
        g_screen_ctrl_rx.ack_in_progress = 1U;
        g_screen_ctrl_rx.ack_clock_started = 0U;
        g_screen_ctrl_rx.ack_low = 0U;
    }
}

static void PowerLink_ScreenCtrlHandleSclFalling(void)
{
    uint8_t ack_low;

    if ((g_screen_ctrl_rx.active == 0U) || (g_screen_ctrl_rx.ack_in_progress == 0U))
    {
        return;
    }

    if (g_screen_ctrl_rx.ack_clock_started == 0U)
    {
        ack_low = 0U;

        if (g_screen_ctrl_rx.address_phase != 0U)
        {
            uint8_t address = (uint8_t)(g_screen_ctrl_rx.current_byte >> 1U);
            uint8_t read_request = (uint8_t)(g_screen_ctrl_rx.current_byte & 0x01U);

            if ((address == (uint8_t)SCREEN_CTRL_I2C_ADDR) && (read_request == 0U))
            {
                g_screen_ctrl_rx.matched = 1U;
                ack_low = 1U;
            }
        }
        else if ((g_screen_ctrl_rx.matched != 0U) &&
                 (g_screen_ctrl_rx.byte_index < (uint16_t)sizeof(ScreenControlPacket)))
        {
            g_screen_ctrl_rx.buffer[g_screen_ctrl_rx.byte_index] = g_screen_ctrl_rx.current_byte;
            ack_low = 1U;
        }

        g_screen_ctrl_rx.ack_low = ack_low;
        if (ack_low != 0U)
        {
            /* Drive SDA low only during the ACK bit. */
            GPIOD->OTYPER |= GPIO_PIN_6;
            GPIOD->BSRR = ((uint32_t)GPIO_PIN_6 << 16U);
            GPIOD->MODER = (GPIOD->MODER & ~(0x3UL << (6U * 2U))) | (0x1UL << (6U * 2U));
        }
        return;
    }

    if (g_screen_ctrl_rx.ack_low != 0U)
    {
        /* Release SDA after the ACK bit has completed. */
        GPIOD->BSRR = GPIO_PIN_6;
        GPIOD->MODER &= ~(0x3UL << (6U * 2U));
    }

    g_screen_ctrl_rx.ack_in_progress = 0U;
    g_screen_ctrl_rx.ack_clock_started = 0U;
    g_screen_ctrl_rx.bit_count = 0U;
    g_screen_ctrl_rx.current_byte = 0U;

    if (g_screen_ctrl_rx.address_phase != 0U)
    {
        if (g_screen_ctrl_rx.ack_low != 0U)
        {
            g_screen_ctrl_rx.address_phase = 0U;
        }
        else
        {
            PowerLink_ScreenCtrlReceiverReset();
        }
        return;
    }

    if (g_screen_ctrl_rx.ack_low != 0U)
    {
        g_screen_ctrl_rx.byte_index++;
    }
    else
    {
        PowerLink_ScreenCtrlReceiverReset();
    }
}

static uint8_t PowerLink_CopyAsciiText(char *dst, size_t dst_size, const char *src)
{
    size_t src_index;
    size_t dst_index;

    if ((dst == NULL) || (dst_size == 0U))
    {
        return 0U;
    }

    dst[0] = '\0';
    if (src == NULL)
    {
        return 0U;
    }

    dst_index = 0U;
    for (src_index = 0U; src[src_index] != '\0'; src_index++)
    {
        unsigned char ch = (unsigned char)src[src_index];

        if ((ch < 0x20U) || (ch > 0x7EU))
        {
            dst[0] = '\0';
            return 0U;
        }

        if (dst_index < (dst_size - 1U))
        {
            dst[dst_index] = (char)ch;
            dst_index++;
        }
    }

    dst[dst_index] = '\0';
    return (uint8_t)(dst_index > 0U);
}

static uint8_t PowerLink_ScreenPacketEqualExceptClock(const ScreenSyncPacket *lhs,
                                                      const ScreenSyncPacket *rhs)
{
    ScreenSyncPacket left;
    ScreenSyncPacket right;

    if ((lhs == NULL) || (rhs == NULL))
    {
        return 0U;
    }

    left = *lhs;
    right = *rhs;

    left.sequence = 0U;
    right.sequence = 0U;
    left.year = 0U;
    left.month = 0U;
    left.day = 0U;
    left.hour = 0U;
    left.minute = 0U;
    left.second = 0U;
    right.year = 0U;
    right.month = 0U;
    right.day = 0U;
    right.hour = 0U;
    right.minute = 0U;
    right.second = 0U;
    left.checksum = 0U;
    right.checksum = 0U;

    return (uint8_t)(memcmp(&left, &right, sizeof(left)) == 0);
}

static void PowerLink_ConfigEspUart(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    (void)HAL_UART_DeInit(&huart2);

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_USART2_CLK_ENABLE();

    GPIO_InitStruct.Pin = GPIO_PIN_2 | GPIO_PIN_3;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF7_USART2;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    huart2.Instance = USART2;
    huart2.Init.BaudRate = 115200;
    huart2.Init.WordLength = UART_WORDLENGTH_8B;
    huart2.Init.StopBits = UART_STOPBITS_1;
    huart2.Init.Parity = UART_PARITY_NONE;
    huart2.Init.Mode = UART_MODE_TX_RX;
    huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    huart2.Init.OverSampling = UART_OVERSAMPLING_16;
    if (HAL_UART_Init(&huart2) != HAL_OK)
    {
        Error_Handler();
    }

    /* Match the known-good iic_test_1 USART2 configuration and IRQ priority. */
    HAL_NVIC_SetPriority(USART2_IRQn, 0U, 0U);
    HAL_NVIC_EnableIRQ(USART2_IRQn);
}

static void PowerLink_ConfigScreenIic(void)
{
    __HAL_RCC_GPIOD_CLK_ENABLE();

    MyIIC_SetPins(&g_power_link_iic, GPIOD, GPIO_PIN_5, GPIOD, GPIO_PIN_6);
    MyIIC_SetSpeed(&g_power_link_iic, POWER_LINK_SCREEN_IIC_DELAY_US);
    MyIIC_SetTimeout(&g_power_link_iic, POWER_LINK_SCREEN_IIC_TIMEOUT_MS);

    if (MyIIC_Init(&g_power_link_iic) != HAL_OK)
    {
        Error_Handler();
    }

    (void)MyIIC_BusRecover(&g_power_link_iic);
}

static uint8_t PowerLink_ParseUint2(const char *text, uint8_t *value)
{
    if ((text == NULL) || (value == NULL) ||
        (PowerLink_IsDigit(text[0]) == 0U) ||
        (PowerLink_IsDigit(text[1]) == 0U))
    {
        return 0U;
    }

    *value = (uint8_t)(((uint8_t)(text[0] - '0') * 10U) + (uint8_t)(text[1] - '0'));
    return 1U;
}

static uint8_t PowerLink_ParseUint4(const char *text, uint16_t *value)
{
    if ((text == NULL) || (value == NULL) ||
        (PowerLink_IsDigit(text[0]) == 0U) ||
        (PowerLink_IsDigit(text[1]) == 0U) ||
        (PowerLink_IsDigit(text[2]) == 0U) ||
        (PowerLink_IsDigit(text[3]) == 0U))
    {
        return 0U;
    }

    *value = (uint16_t)(((uint16_t)(text[0] - '0') * 1000U) +
                        ((uint16_t)(text[1] - '0') * 100U) +
                        ((uint16_t)(text[2] - '0') * 10U) +
                        (uint16_t)(text[3] - '0'));
    return 1U;
}

static uint8_t PowerLink_ParseWeatherDateTime(const ESP01_WeatherState *weather,
                                              ScreenSyncPacket *packet)
{
    uint16_t year;
    uint8_t month;
    uint8_t day;
    uint8_t hour;
    uint8_t minute;
    uint8_t second;

    if ((weather == NULL) || (packet == NULL))
    {
        return 0U;
    }

    if ((strlen(weather->date) < 10U) || (strlen(weather->time) < 8U))
    {
        return 0U;
    }

    if ((weather->date[4] != '-') || (weather->date[7] != '-') ||
        (weather->time[2] != ':') || (weather->time[5] != ':'))
    {
        return 0U;
    }

    if ((PowerLink_ParseUint4(&weather->date[0], &year) == 0U) ||
        (PowerLink_ParseUint2(&weather->date[5], &month) == 0U) ||
        (PowerLink_ParseUint2(&weather->date[8], &day) == 0U) ||
        (PowerLink_ParseUint2(&weather->time[0], &hour) == 0U) ||
        (PowerLink_ParseUint2(&weather->time[3], &minute) == 0U) ||
        (PowerLink_ParseUint2(&weather->time[6], &second) == 0U))
    {
        return 0U;
    }

    packet->year = year;
    packet->month = month;
    packet->day = day;
    packet->hour = hour;
    packet->minute = minute;
    packet->second = second;

    return 1U;
}

static void PowerLink_RequestStatus(void)
{
    g_last_status_query_tick = HAL_GetTick();
    (void)ESP01_GetProto(&g_power_link_esp01);
    (void)ESP01_GetStatus(&g_power_link_esp01);
    (void)ESP01_GetWeb(&g_power_link_esp01);
    (void)ESP01_GetCity(&g_power_link_esp01);
    (void)ESP01_GetWeather(&g_power_link_esp01);
    (void)ESP01_WiFiList(&g_power_link_esp01);
    (void)ESP01_WiFiScan(&g_power_link_esp01);
}

static void PowerLink_UpdateScreenPacket(const ESP01_State *state)
{
    ScreenSyncPacket packet;
    uint8_t saved_count;
    uint8_t scan_count;
    uint8_t i;
    uint32_t now;
    uint8_t clock_only_update;

    if (state == NULL)
    {
        return;
    }

    ScreenSync_InitPacket(&packet);
    if ((state->weather.valid != 0U) &&
        (PowerLink_ParseWeatherDateTime(&state->weather, &packet) != 0U))
    {
        packet.weather_valid = 1U;
    }
    else if ((g_screen_packet_ready != 0U) && (g_screen_packet.weather_valid != 0U))
    {
        packet.year = g_screen_packet.year;
        packet.month = g_screen_packet.month;
        packet.day = g_screen_packet.day;
        packet.hour = g_screen_packet.hour;
        packet.minute = g_screen_packet.minute;
        packet.second = g_screen_packet.second;
        packet.weather_valid = g_screen_packet.weather_valid;
    }

    packet.sequence = ++g_screen_packet_sequence;
    packet.wifi_connected = state->wifi.connected;
    packet.button_mask = PowerLink_BuildButtonMask(&state->buttons);
    saved_count = state->saved_count;
    if (saved_count > SCREEN_SYNC_WIFI_SAVED_COUNT)
    {
        saved_count = SCREEN_SYNC_WIFI_SAVED_COUNT;
    }
    scan_count = state->scan_count;
    if (scan_count > SCREEN_SYNC_WIFI_SCAN_COUNT)
    {
        scan_count = SCREEN_SYNC_WIFI_SCAN_COUNT;
    }
    packet.saved_count = saved_count;
    packet.scan_count = scan_count;
    ScreenSync_CopyText(packet.wifi_ssid,
                        sizeof(packet.wifi_ssid),
                        (state->wifi.ssid[0] != '\0') ? state->wifi.ssid : "--");
    for (i = 0U; i < SCREEN_SYNC_WIFI_SAVED_COUNT; i++)
    {
        ScreenSync_CopyText(packet.saved_wifi[i],
                            sizeof(packet.saved_wifi[i]),
                            (i < saved_count) ? state->saved[i].ssid : "");
    }
    for (i = 0U; i < SCREEN_SYNC_WIFI_SCAN_COUNT; i++)
    {
        ScreenSync_CopyText(packet.scan_wifi[i],
                            sizeof(packet.scan_wifi[i]),
                            (i < scan_count) ? state->scan[i].ssid : "");
    }

    if (state->web_url[0] != '\0')
    {
        ScreenSync_CopyText(packet.web_url,
                            sizeof(packet.web_url),
                            state->web_url);
    }
    else if (state->wifi.ip[0] != '\0')
    {
        char fallback_url[SCREEN_SYNC_URL_MAX];

        /* Fall back to the current IP address when ESP01 does not publish a URL yet. */
        (void)snprintf(fallback_url, sizeof(fallback_url), "http://%s", state->wifi.ip);
        ScreenSync_CopyText(packet.web_url,
                            sizeof(packet.web_url),
                            fallback_url);
    }
    else
    {
        ScreenSync_CopyText(packet.web_url,
                            sizeof(packet.web_url),
                            "--");
    }

    ScreenSync_CopyText(packet.web_mdns,
                        sizeof(packet.web_mdns),
                        (state->web_mdns[0] != '\0') ? state->web_mdns : "http://esp01-panel.local");
    if (PowerLink_CopyAsciiText(packet.city,
                                sizeof(packet.city),
                                (state->city[0] != '\0') ? state->city : NULL) == 0U)
    {
        packet.city[0] = '\0';
    }
    if (PowerLink_CopyAsciiText(packet.temperature,
                                sizeof(packet.temperature),
                                ((state->weather.valid != 0U) && (state->weather.temp[0] != '\0')) ?
                                    state->weather.temp : NULL) == 0U)
    {
        packet.temperature[0] = '\0';
    }
    if (PowerLink_CopyAsciiText(packet.climate,
                                sizeof(packet.climate),
                                ((state->weather.valid != 0U) && (state->weather.climate[0] != '\0')) ?
                                    state->weather.climate : NULL) == 0U)
    {
        packet.climate[0] = '\0';
    }
    if (PowerLink_CopyAsciiText(packet.dressing,
                                sizeof(packet.dressing),
                                ((state->weather.valid != 0U) && (state->weather.dressing[0] != '\0')) ?
                                    state->weather.dressing : NULL) == 0U)
    {
        packet.dressing[0] = '\0';
    }
    if (PowerLink_CopyAsciiText(packet.flu,
                                sizeof(packet.flu),
                                ((state->weather.valid != 0U) && (state->weather.flu[0] != '\0')) ?
                                    state->weather.flu : NULL) == 0U)
    {
        packet.flu[0] = '\0';
    }
    if (PowerLink_CopyAsciiText(packet.uv,
                                sizeof(packet.uv),
                                ((state->weather.valid != 0U) && (state->weather.uv[0] != '\0')) ?
                                    state->weather.uv : NULL) == 0U)
    {
        packet.uv[0] = '\0';
    }

    ScreenSync_Seal(&packet);
    now = HAL_GetTick();
    clock_only_update = 0U;
    if ((g_screen_packet_ready != 0U) &&
        (PowerLink_ScreenPacketEqualExceptClock(&g_screen_packet, &packet) != 0U))
    {
        clock_only_update = 1U;
    }

    g_screen_packet = packet;
    g_screen_packet_ready = 1U;

    if ((clock_only_update != 0U) &&
        ((now - g_last_screen_push_tick) < POWER_LINK_SCREEN_CLOCK_RESYNC_MS))
    {
        return;
    }

    g_screen_packet_dirty = 1U;
}

static HAL_StatusTypeDef PowerLink_PushScreenPacket(void)
{
    HAL_StatusTypeDef status;

    if (MyIIC_Init(&g_power_link_iic) != HAL_OK)
    {
        return HAL_ERROR;
    }

    status = MyIIC_MasterTransmit(&g_power_link_iic,
                                  SCREEN_SYNC_I2C_ADDR,
                                  (const uint8_t *)&g_screen_packet,
                                  (uint16_t)sizeof(g_screen_packet));
    if (status != HAL_OK)
    {
        (void)MyIIC_BusRecover(&g_power_link_iic);
    }

    return status;
}

static void PowerLink_ProcessScreenControl(void)
{
    ScreenControlPacket packet;
    HAL_StatusTypeDef status;

    g_power_link_ctrl_poll_count++;
    status = MyIIC_SlaveReceiveFrame(&g_power_link_iic,
                                     SCREEN_CTRL_I2C_ADDR,
                                     (uint8_t *)&packet,
                                     (uint16_t)sizeof(packet),
                                     POWER_LINK_SCREEN_CTRL_WAIT_MS);
    if (status == HAL_TIMEOUT)
    {
        return;
    }

    if (status != HAL_OK)
    {
        g_power_link_ctrl_last_status = (uint32_t)status;
        (void)MyIIC_BusRecover(&g_power_link_iic);
        return;
    }

    g_power_link_ctrl_last_status = (uint32_t)HAL_OK;

    g_power_link_ctrl_rx_count++;
    if (ScreenControl_Validate(&packet) == 0U)
    {
        g_power_link_ctrl_validate_fail_count++;
        return;
    }

    g_power_link_ctrl_last_sequence_seen = packet.sequence;
    if (packet.sequence == g_last_control_sequence)
    {
        g_power_link_ctrl_duplicate_count++;
        return;
    }

    g_last_control_sequence = packet.sequence;
    g_last_control_rx_tick = HAL_GetTick();
    g_power_link_ctrl_last_signal_type = packet.signal_type;
    g_power_link_ctrl_last_signal_enabled = packet.signal_enabled;
    g_power_link_ctrl_last_frequency_hz = packet.frequency_hz;
    g_last_control_packet = packet;
    g_control_packet_pending = 0U;
    SignalWaveService_HandleControlPacket(&packet);

    PowerLink_HandleUiActions(&packet);
    PowerLink_PublishDeviceSnapshot(&packet);
    g_last_ui_snapshot = packet;
    g_last_ui_snapshot_ready = 1U;
}

static uint8_t PowerLink_BuildButtonMask(const ESP01_ButtonState *buttons)
{
    uint8_t mask = 0U;

    if (buttons == NULL)
    {
        return 0U;
    }

    if (buttons->key1 != 0U)
    {
        mask |= SCREEN_CTRL_BUTTON_1_MASK;
    }
    if (buttons->key2 != 0U)
    {
        mask |= SCREEN_CTRL_BUTTON_2_MASK;
    }
    if (buttons->key3 != 0U)
    {
        mask |= SCREEN_CTRL_BUTTON_3_MASK;
    }

    return mask;
}

static void PowerLink_HandleUiActions(const ScreenControlPacket *packet)
{
    uint8_t previous_button_mask;
    uint8_t current_button_mask;
    uint8_t changed_mask;

    if (packet == NULL)
    {
        return;
    }

    previous_button_mask = g_last_ui_snapshot_ready != 0U ? g_last_ui_snapshot.button_mask : 0U;
    current_button_mask = packet->button_mask;
    changed_mask = (uint8_t)(previous_button_mask ^ current_button_mask);

    if ((changed_mask & SCREEN_CTRL_BUTTON_1_MASK) != 0U)
    {
        (void)ESP01_SetButton(&g_power_link_esp01,
                              1U,
                              (current_button_mask & SCREEN_CTRL_BUTTON_1_MASK) != 0U);
    }
    if ((changed_mask & SCREEN_CTRL_BUTTON_2_MASK) != 0U)
    {
        (void)ESP01_SetButton(&g_power_link_esp01,
                              2U,
                              (current_button_mask & SCREEN_CTRL_BUTTON_2_MASK) != 0U);
    }
    if ((changed_mask & SCREEN_CTRL_BUTTON_3_MASK) != 0U)
    {
        (void)ESP01_SetButton(&g_power_link_esp01,
                              3U,
                              (current_button_mask & SCREEN_CTRL_BUTTON_3_MASK) != 0U);
    }

    switch ((ScreenControlActionType)packet->action_type)
    {
    case SCREEN_CTRL_ACTION_SET_CITY:
        if (packet->text1[0] != '\0')
        {
            (void)ESP01_SetCity(&g_power_link_esp01, packet->text1);
        }
        break;

    case SCREEN_CTRL_ACTION_WIFI_SCAN:
        (void)ESP01_WiFiScan(&g_power_link_esp01);
        break;

    case SCREEN_CTRL_ACTION_WIFI_CONNECT:
        if (packet->text1[0] != '\0')
        {
            (void)ESP01_WiFiConnect(&g_power_link_esp01, packet->text1, packet->text2);
            (void)ESP01_WiFiList(&g_power_link_esp01);
            (void)ESP01_WiFiScan(&g_power_link_esp01);
        }
        break;

    case SCREEN_CTRL_ACTION_WIFI_SELECT:
        if (packet->text1[0] != '\0')
        {
            (void)ESP01_WiFiSelect(&g_power_link_esp01, packet->text1);
            (void)ESP01_WiFiList(&g_power_link_esp01);
            (void)ESP01_WiFiScan(&g_power_link_esp01);
        }
        break;

    case SCREEN_CTRL_ACTION_WIFI_FORGET:
        if (packet->text1[0] != '\0')
        {
            (void)ESP01_WiFiForget(&g_power_link_esp01, packet->text1);
            (void)ESP01_WiFiList(&g_power_link_esp01);
            (void)ESP01_WiFiScan(&g_power_link_esp01);
        }
        break;

    case SCREEN_CTRL_ACTION_REFRESH_WEATHER:
        (void)ESP01_GetWeather(&g_power_link_esp01);
        break;

    case SCREEN_CTRL_ACTION_NONE:
    default:
        break;
    }
}

static void PowerLink_PublishDeviceSnapshot(const ScreenControlPacket *packet)
{
    char load_temp[16];
    char load_power[16];
    char psu_voltage[16];
    char psu_current[16];

    if (packet == NULL)
    {
        return;
    }

    ScreenSync_CopyText(load_temp, sizeof(load_temp), "--");

    if (packet->supply_output_enabled != 0U)
    {
        PowerLink_FormatCenti(psu_voltage, sizeof(psu_voltage), packet->supply_voltage_centivolts);
        PowerLink_FormatCenti(psu_current, sizeof(psu_current), packet->supply_current_centiamps);
    }
    else
    {
        ScreenSync_CopyText(psu_voltage, sizeof(psu_voltage), "0.00");
        ScreenSync_CopyText(psu_current, sizeof(psu_current), "0.00");
    }

    if (packet->load_output_enabled == 0U)
    {
        ScreenSync_CopyText(load_power, sizeof(load_power), "0.0");
    }
    else if (packet->load_mode == 1U)
    {
        PowerLink_FormatDeci(load_power, sizeof(load_power), packet->load_power_deciwatts);
    }
    else
    {
        ScreenSync_CopyText(load_power, sizeof(load_power), "--");
    }

    (void)ESP01_SendDeviceAll(&g_power_link_esp01,
                              load_temp,
                              load_power,
                              psu_voltage,
                              psu_current);
}

static void PowerLink_FormatCenti(char *buffer, size_t buffer_size, uint16_t value)
{
    if ((buffer == NULL) || (buffer_size == 0U))
    {
        return;
    }

    (void)snprintf(buffer,
                   buffer_size,
                   "%u.%02u",
                   (unsigned int)(value / 100U),
                   (unsigned int)(value % 100U));
}

static void PowerLink_FormatDeci(char *buffer, size_t buffer_size, uint16_t value)
{
    if ((buffer == NULL) || (buffer_size == 0U))
    {
        return;
    }

    (void)snprintf(buffer,
                   buffer_size,
                   "%u.%01u",
                   (unsigned int)(value / 10U),
                   (unsigned int)(value % 10U));
}

static void PowerLink_OnLine(ESP01_Handle *ctx, const char *line)
{
    (void)ctx;

    PowerLinkDebug_OnLine(line);
}

static void PowerLink_OnAck(ESP01_Handle *ctx, const char *command)
{
    (void)ctx;
    (void)command;
}

static void PowerLink_OnError(ESP01_Handle *ctx,
                              const char *group,
                              const char *reason,
                              const char *detail)
{
    (void)ctx;
    (void)group;
    (void)reason;
    (void)detail;
}

static void PowerLink_OnWarn(ESP01_Handle *ctx,
                             const char *group,
                             const char *reason,
                             const char *detail)
{
    (void)ctx;
    (void)group;
    (void)reason;
    (void)detail;
}

static void PowerLink_OnStateChanged(ESP01_Handle *ctx)
{
    if (ctx == NULL)
    {
        return;
    }

    PowerLinkDebug_OnStateChanged();
    PowerLink_UpdateScreenPacket(&ctx->state);
}
