#ifndef POWER_LINK_DEBUG_H
#define POWER_LINK_DEBUG_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

#include <stdint.h>

#define POWER_LINK_DEBUG_LAST_LINE_MAX 128U
#define POWER_LINK_DEBUG_HISTORY_DEPTH 4U

typedef enum
{
    POWER_LINK_DEBUG_PARSE_UNKNOWN = 0,
    POWER_LINK_DEBUG_PARSE_PROTO,
    POWER_LINK_DEBUG_PARSE_ACK,
    POWER_LINK_DEBUG_PARSE_ERR,
    POWER_LINK_DEBUG_PARSE_WARN,
    POWER_LINK_DEBUG_PARSE_CITY,
    POWER_LINK_DEBUG_PARSE_WIFI,
    POWER_LINK_DEBUG_PARSE_WEB,
    POWER_LINK_DEBUG_PARSE_WEATHER,
    POWER_LINK_DEBUG_PARSE_BUTTON,
    POWER_LINK_DEBUG_PARSE_DEVICE_STATUS
} PowerLinkDebugParseKind;

typedef struct
{
    uint32_t rx_byte_count;
    uint32_t rx_line_count;
    uint32_t uart_irq_count;
    uint32_t uart_error_count;
    uint32_t uart_zero_error_count;
    uint32_t uart_rxne_flag_count;
    uint32_t uart_pe_flag_count;
    uint32_t uart_fe_flag_count;
    uint32_t uart_ne_flag_count;
    uint32_t uart_ore_flag_count;
    uint32_t rx_restart_count;
    uint32_t state_change_count;
    uint32_t last_rx_tick;
    uint32_t last_line_tick;
    uint32_t last_error_tick;
    uint32_t last_state_tick;
    uint32_t last_uart_error_code;
    uint32_t last_uart_sr;
    uint32_t last_uart_cr1;
    uint32_t last_uart_cr3;
    uint32_t parsed_unknown_count;
    uint32_t parsed_proto_count;
    uint32_t parsed_ack_count;
    uint32_t parsed_err_count;
    uint32_t parsed_warn_count;
    uint32_t parsed_city_count;
    uint32_t parsed_wifi_count;
    uint32_t parsed_web_count;
    uint32_t parsed_weather_count;
    uint32_t parsed_button_count;
    uint32_t parsed_device_status_count;
    uint16_t last_line_length;
    uint16_t last_unknown_line_length;
    uint8_t last_parsed_kind;
    uint8_t line_history_write_index;
    uint8_t line_history_count;
    uint8_t last_restart_ok;
    char last_line[POWER_LINK_DEBUG_LAST_LINE_MAX];
    char last_unknown_line[POWER_LINK_DEBUG_LAST_LINE_MAX];
    char line_history[POWER_LINK_DEBUG_HISTORY_DEPTH][POWER_LINK_DEBUG_LAST_LINE_MAX];
} PowerLinkDebugSnapshot;

/* Exported on purpose so it can be watched directly in the Keil debugger. */
extern volatile PowerLinkDebugSnapshot g_power_link_debug_snapshot;

void PowerLinkDebug_Init(void);
void PowerLinkDebug_OnRxByte(uint8_t byte);
void PowerLinkDebug_OnLine(const char *line);
void PowerLinkDebug_OnParsedLine(PowerLinkDebugParseKind kind, const char *line);
void PowerLinkDebug_OnUartIrq(uint32_t sr, uint32_t cr1, uint32_t cr3);
void PowerLinkDebug_OnUartError(uint32_t error_code);
void PowerLinkDebug_OnReceiveRestart(HAL_StatusTypeDef status);
void PowerLinkDebug_OnStateChanged(void);
void PowerLinkDebug_GetSnapshot(PowerLinkDebugSnapshot *snapshot);

#ifdef __cplusplus
}
#endif

#endif
