#include "power_link_debug.h"

#include <string.h>

volatile PowerLinkDebugSnapshot g_power_link_debug_snapshot;

static uint16_t PowerLinkDebug_CopyText(char *dst, uint16_t dst_size, const char *text);
static void PowerLinkDebug_StoreHistoryLine(const char *line);

void PowerLinkDebug_Init(void)
{
    memset((void *)&g_power_link_debug_snapshot, 0, sizeof(g_power_link_debug_snapshot));
}

void PowerLinkDebug_OnRxByte(uint8_t byte)
{
    (void)byte;

    g_power_link_debug_snapshot.rx_byte_count++;
    g_power_link_debug_snapshot.last_rx_tick = HAL_GetTick();
}

void PowerLinkDebug_OnLine(const char *line)
{
    g_power_link_debug_snapshot.rx_line_count++;
    g_power_link_debug_snapshot.last_line_tick = HAL_GetTick();
    g_power_link_debug_snapshot.last_line_length =
        PowerLinkDebug_CopyText((char *)g_power_link_debug_snapshot.last_line,
                                (uint16_t)sizeof(g_power_link_debug_snapshot.last_line),
                                line);
    PowerLinkDebug_StoreHistoryLine(line);
}

void PowerLinkDebug_OnParsedLine(PowerLinkDebugParseKind kind, const char *line)
{
    g_power_link_debug_snapshot.last_parsed_kind = (uint8_t)kind;

    switch (kind)
    {
    case POWER_LINK_DEBUG_PARSE_PROTO:
        g_power_link_debug_snapshot.parsed_proto_count++;
        break;

    case POWER_LINK_DEBUG_PARSE_ACK:
        g_power_link_debug_snapshot.parsed_ack_count++;
        break;

    case POWER_LINK_DEBUG_PARSE_ERR:
        g_power_link_debug_snapshot.parsed_err_count++;
        break;

    case POWER_LINK_DEBUG_PARSE_WARN:
        g_power_link_debug_snapshot.parsed_warn_count++;
        break;

    case POWER_LINK_DEBUG_PARSE_CITY:
        g_power_link_debug_snapshot.parsed_city_count++;
        break;

    case POWER_LINK_DEBUG_PARSE_WIFI:
        g_power_link_debug_snapshot.parsed_wifi_count++;
        break;

    case POWER_LINK_DEBUG_PARSE_WEB:
        g_power_link_debug_snapshot.parsed_web_count++;
        break;

    case POWER_LINK_DEBUG_PARSE_WEATHER:
        g_power_link_debug_snapshot.parsed_weather_count++;
        break;

    case POWER_LINK_DEBUG_PARSE_BUTTON:
        g_power_link_debug_snapshot.parsed_button_count++;
        break;

    case POWER_LINK_DEBUG_PARSE_DEVICE_STATUS:
        g_power_link_debug_snapshot.parsed_device_status_count++;
        break;

    case POWER_LINK_DEBUG_PARSE_UNKNOWN:
    default:
        g_power_link_debug_snapshot.parsed_unknown_count++;
        g_power_link_debug_snapshot.last_unknown_line_length =
            PowerLinkDebug_CopyText((char *)g_power_link_debug_snapshot.last_unknown_line,
                                    (uint16_t)sizeof(g_power_link_debug_snapshot.last_unknown_line),
                                    line);
        break;
    }
}

void PowerLinkDebug_OnUartIrq(uint32_t sr, uint32_t cr1, uint32_t cr3)
{
    g_power_link_debug_snapshot.uart_irq_count++;
    g_power_link_debug_snapshot.last_uart_sr = sr;
    g_power_link_debug_snapshot.last_uart_cr1 = cr1;
    g_power_link_debug_snapshot.last_uart_cr3 = cr3;

    if ((sr & USART_SR_RXNE) != 0U)
    {
        g_power_link_debug_snapshot.uart_rxne_flag_count++;
    }

    if ((sr & USART_SR_PE) != 0U)
    {
        g_power_link_debug_snapshot.uart_pe_flag_count++;
    }

    if ((sr & USART_SR_FE) != 0U)
    {
        g_power_link_debug_snapshot.uart_fe_flag_count++;
    }

    if ((sr & USART_SR_NE) != 0U)
    {
        g_power_link_debug_snapshot.uart_ne_flag_count++;
    }

    if ((sr & USART_SR_ORE) != 0U)
    {
        g_power_link_debug_snapshot.uart_ore_flag_count++;
    }
}

void PowerLinkDebug_OnUartError(uint32_t error_code)
{
    g_power_link_debug_snapshot.uart_error_count++;
    g_power_link_debug_snapshot.last_error_tick = HAL_GetTick();
    g_power_link_debug_snapshot.last_uart_error_code = error_code;
    if (error_code == HAL_UART_ERROR_NONE)
    {
        g_power_link_debug_snapshot.uart_zero_error_count++;
    }
}

void PowerLinkDebug_OnReceiveRestart(HAL_StatusTypeDef status)
{
    g_power_link_debug_snapshot.rx_restart_count++;
    g_power_link_debug_snapshot.last_restart_ok = (status == HAL_OK) ? 1U : 0U;
}

void PowerLinkDebug_OnStateChanged(void)
{
    g_power_link_debug_snapshot.state_change_count++;
    g_power_link_debug_snapshot.last_state_tick = HAL_GetTick();
}

void PowerLinkDebug_GetSnapshot(PowerLinkDebugSnapshot *snapshot)
{
    if (snapshot == NULL)
    {
        return;
    }

    *snapshot = *(const PowerLinkDebugSnapshot *)&g_power_link_debug_snapshot;
}

static uint16_t PowerLinkDebug_CopyText(char *dst, uint16_t dst_size, const char *text)
{
    size_t copy_length;

    if ((dst == NULL) || (dst_size == 0U))
    {
        return 0U;
    }

    if (text == NULL)
    {
        dst[0] = '\0';
        return 0U;
    }

    copy_length = strlen(text);
    if (copy_length >= dst_size)
    {
        copy_length = (size_t)dst_size - 1U;
    }

    memcpy(dst, text, copy_length);
    dst[copy_length] = '\0';
    return (uint16_t)copy_length;
}

static void PowerLinkDebug_StoreHistoryLine(const char *line)
{
    uint8_t write_index;

    write_index = g_power_link_debug_snapshot.line_history_write_index;
    if (write_index >= POWER_LINK_DEBUG_HISTORY_DEPTH)
    {
        write_index = 0U;
    }

    (void)PowerLinkDebug_CopyText((char *)g_power_link_debug_snapshot.line_history[write_index],
                                  (uint16_t)sizeof(g_power_link_debug_snapshot.line_history[write_index]),
                                  line);

    write_index++;
    if (write_index >= POWER_LINK_DEBUG_HISTORY_DEPTH)
    {
        write_index = 0U;
    }

    g_power_link_debug_snapshot.line_history_write_index = write_index;
    if (g_power_link_debug_snapshot.line_history_count < POWER_LINK_DEBUG_HISTORY_DEPTH)
    {
        g_power_link_debug_snapshot.line_history_count++;
    }
}
