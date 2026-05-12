#include "ui_runtime_data.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ui_uart_link.h"

#define UI_UART_LINE_MAX 160U

typedef struct
{
    uint8_t supply_mode;
    uint8_t supply_output_enabled;
    uint8_t load_mode;
    uint8_t load_output_enabled;
    uint16_t supply_voltage_centivolts;
    uint16_t supply_current_centiamps;
    uint16_t load_current_centiamps;
    uint16_t load_power_deciwatts;
    uint16_t load_resistance_deciohms;
} UiRuntimeCommandState;

typedef struct
{
    uint8_t ready;
    uint8_t supply;
    uint8_t load;
    uint8_t button_event;
    uint8_t button;
    uint8_t city;
    uint8_t wifi_scan;
    uint8_t wifi_connect;
    uint8_t wifi_select;
    uint8_t wifi_forget;
    uint8_t weather_refresh;
    uint8_t button_index;
    uint8_t button_enabled;
    char wifi_ssid[UI_RUNTIME_WIFI_SLOT_MAX];
    char wifi_password[UI_RUNTIME_TEXT_MAX];
} UiRuntimePendingTxState;

static UiRuntimeSnapshot g_runtime_snapshot;
static UiRuntimeCommandState g_runtime_commands;
static UiRuntimePendingTxState g_pending_tx;
static uint32_t g_runtime_sequence = 1U;

static void UiRuntimeData_BumpSequence(void);
static void UiRuntimeData_SetDefaultSnapshot(void);
static void UiRuntimeData_ProcessIncoming(void);
static void UiRuntimeData_ProcessCommand(char *line);
static void UiRuntimeData_FlushTx(void);
static void UiRuntimeData_SendOk(void);
static void UiRuntimeData_SendErr(const char *reason);
static uint8_t UiRuntimeData_SplitFields(char *buffer, char delimiter, char **fields, uint8_t max_fields);
static void UiRuntimeData_SanitizeField(char *dst, size_t dst_size, const char *src);
static const char *UiRuntimeData_SupplyModeName(uint8_t mode);
static const char *UiRuntimeData_LoadModeName(uint8_t mode);
static uint8_t UiRuntimeData_ParseU8(const char *text, uint8_t *value);
static uint8_t UiRuntimeData_ParseDateTime(const char *text,
                                           uint16_t *year,
                                           uint8_t *month,
                                           uint8_t *day,
                                           uint8_t *hour,
                                           uint8_t *minute,
                                           uint8_t *second);
static void UiRuntimeData_SendHelp(void);
static void UiRuntimeData_SendSnapshot(void);

void UiRuntimeData_CopyText(char *dst, size_t dst_size, const char *src)
{
    if ((dst == NULL) || (dst_size == 0U))
    {
        return;
    }

    if (src == NULL)
    {
        dst[0] = '\0';
        return;
    }

    strncpy(dst, src, dst_size - 1U);
    dst[dst_size - 1U] = '\0';
}

void UiRuntimeData_Init(void)
{
    memset(&g_runtime_snapshot, 0, sizeof(g_runtime_snapshot));
    memset(&g_runtime_commands, 0, sizeof(g_runtime_commands));
    memset(&g_pending_tx, 0, sizeof(g_pending_tx));
    g_runtime_sequence = 1U;
    UiRuntimeData_SetDefaultSnapshot();

    g_runtime_commands.supply_mode = 0U;
    g_runtime_commands.supply_voltage_centivolts = 1200U;
    g_runtime_commands.supply_current_centiamps = 150U;
    g_runtime_commands.load_mode = 0U;
    g_runtime_commands.load_current_centiamps = 120U;
    g_runtime_commands.load_power_deciwatts = 150U;
    g_runtime_commands.load_resistance_deciohms = 100U;

    g_pending_tx.ready = 1U;
    g_pending_tx.supply = 1U;
    g_pending_tx.load = 1U;
    g_pending_tx.button = 1U;
    g_pending_tx.city = 1U;
}

void UiRuntimeData_Task(void)
{
    UiRuntimeData_ProcessIncoming();
    UiRuntimeData_FlushTx();
}

void UiRuntimeData_GetSnapshot(UiRuntimeSnapshot *snapshot)
{
    if (snapshot == NULL)
    {
        return;
    }

    *snapshot = g_runtime_snapshot;
}

void UiRuntimeData_SetSupplyState(uint8_t mode,
                                  bool output_enabled,
                                  uint16_t voltage_centivolts,
                                  uint16_t current_centiamps)
{
    g_runtime_commands.supply_mode = mode;
    g_runtime_commands.supply_output_enabled = output_enabled ? 1U : 0U;
    g_runtime_commands.supply_voltage_centivolts = voltage_centivolts;
    g_runtime_commands.supply_current_centiamps = current_centiamps;
    g_pending_tx.supply = 1U;
}

void UiRuntimeData_SetLoadState(uint8_t mode,
                                bool output_enabled,
                                uint16_t current_centiamps,
                                uint16_t power_deciwatts,
                                uint16_t resistance_deciohms)
{
    g_runtime_commands.load_mode = mode;
    g_runtime_commands.load_output_enabled = output_enabled ? 1U : 0U;
    g_runtime_commands.load_current_centiamps = current_centiamps;
    g_runtime_commands.load_power_deciwatts = power_deciwatts;
    g_runtime_commands.load_resistance_deciohms = resistance_deciohms;
    g_pending_tx.load = 1U;
}

void UiRuntimeData_SetButtonMask(uint8_t button_mask)
{
    g_runtime_snapshot.button_mask = (uint8_t)(button_mask &
                                               (UI_RUNTIME_BUTTON_1_MASK |
                                                UI_RUNTIME_BUTTON_2_MASK |
                                                UI_RUNTIME_BUTTON_3_MASK |
                                                UI_RUNTIME_BUTTON_4_MASK));
    UiRuntimeData_BumpSequence();
    g_pending_tx.button = 1U;
}

void UiRuntimeData_ReportButtonEvent(uint8_t button_index, bool enabled)
{
    if ((button_index < 1U) || (button_index > 4U))
    {
        return;
    }

    g_pending_tx.button_index = button_index;
    g_pending_tx.button_enabled = enabled ? 1U : 0U;
    g_pending_tx.button_event = 1U;
}

void UiRuntimeData_SetCity(const char *city)
{
    UiRuntimeData_CopyText(g_runtime_snapshot.city, sizeof(g_runtime_snapshot.city), city);
    UiRuntimeData_BumpSequence();
    g_pending_tx.city = 1U;
}

void UiRuntimeData_RequestWiFiScan(void)
{
    g_pending_tx.wifi_scan = 1U;
}

void UiRuntimeData_RequestWiFiConnect(const char *ssid, const char *password)
{
    UiRuntimeData_CopyText(g_pending_tx.wifi_ssid, sizeof(g_pending_tx.wifi_ssid), ssid);
    UiRuntimeData_CopyText(g_pending_tx.wifi_password, sizeof(g_pending_tx.wifi_password), password);
    g_pending_tx.wifi_connect = 1U;
}

void UiRuntimeData_RequestWiFiSelect(const char *ssid)
{
    UiRuntimeData_CopyText(g_pending_tx.wifi_ssid, sizeof(g_pending_tx.wifi_ssid), ssid);
    g_pending_tx.wifi_select = 1U;
}

void UiRuntimeData_RequestWiFiForget(const char *ssid)
{
    UiRuntimeData_CopyText(g_pending_tx.wifi_ssid, sizeof(g_pending_tx.wifi_ssid), ssid);
    g_pending_tx.wifi_forget = 1U;
}

void UiRuntimeData_RequestWeatherRefresh(void)
{
    g_pending_tx.weather_refresh = 1U;
}

static void UiRuntimeData_BumpSequence(void)
{
    g_runtime_sequence++;
    g_runtime_snapshot.sequence = g_runtime_sequence;
}

static void UiRuntimeData_SetDefaultSnapshot(void)
{
    g_runtime_snapshot.ready = 1U;
    g_runtime_snapshot.weather_valid = 1U;
    g_runtime_snapshot.wifi_connected = 1U;
    g_runtime_snapshot.button_mask = 0U;
    g_runtime_snapshot.saved_count = 2U;
    g_runtime_snapshot.scan_count = 3U;
    g_runtime_snapshot.sequence = g_runtime_sequence;
    g_runtime_snapshot.year = 2026U;
    g_runtime_snapshot.month = 4U;
    g_runtime_snapshot.day = 4U;
    g_runtime_snapshot.hour = 9U;
    g_runtime_snapshot.minute = 30U;
    g_runtime_snapshot.second = 0U;

    UiRuntimeData_CopyText(g_runtime_snapshot.wifi_ssid, sizeof(g_runtime_snapshot.wifi_ssid), "OfficeNet");
    UiRuntimeData_CopyText(g_runtime_snapshot.saved_wifi[0], sizeof(g_runtime_snapshot.saved_wifi[0]), "OfficeNet");
    UiRuntimeData_CopyText(g_runtime_snapshot.saved_wifi[1], sizeof(g_runtime_snapshot.saved_wifi[1]), "Lab5G");
    UiRuntimeData_CopyText(g_runtime_snapshot.scan_wifi[0], sizeof(g_runtime_snapshot.scan_wifi[0]), "OfficeNet");
    UiRuntimeData_CopyText(g_runtime_snapshot.scan_wifi[1], sizeof(g_runtime_snapshot.scan_wifi[1]), "Lab5G");
    UiRuntimeData_CopyText(g_runtime_snapshot.scan_wifi[2], sizeof(g_runtime_snapshot.scan_wifi[2]), "Phone-Hotspot");
    UiRuntimeData_CopyText(g_runtime_snapshot.web_url, sizeof(g_runtime_snapshot.web_url), "http://192.168.4.1");
    UiRuntimeData_CopyText(g_runtime_snapshot.web_mdns, sizeof(g_runtime_snapshot.web_mdns), "power-tools.local");
    UiRuntimeData_CopyText(g_runtime_snapshot.city, sizeof(g_runtime_snapshot.city), "Shanghai");
    UiRuntimeData_CopyText(g_runtime_snapshot.temperature, sizeof(g_runtime_snapshot.temperature), "26 C");
    UiRuntimeData_CopyText(g_runtime_snapshot.climate, sizeof(g_runtime_snapshot.climate), "Sunny");
    UiRuntimeData_CopyText(g_runtime_snapshot.dressing, sizeof(g_runtime_snapshot.dressing), "Light coat");
    UiRuntimeData_CopyText(g_runtime_snapshot.flu, sizeof(g_runtime_snapshot.flu), "Low");
    UiRuntimeData_CopyText(g_runtime_snapshot.uv, sizeof(g_runtime_snapshot.uv), "Low");
}

static void UiRuntimeData_ProcessIncoming(void)
{
    char line[UI_UART_LINE_MAX];

    while (UiUartLink_DequeueLine(line, sizeof(line)))
    {
        UiRuntimeData_ProcessCommand(line);
    }
}

static void UiRuntimeData_ProcessCommand(char *line)
{
    char work[UI_UART_LINE_MAX];
    char *fields[8];
    uint8_t field_count;
    uint8_t value_u8;
    uint16_t year;
    uint8_t month;
    uint8_t day;
    uint8_t hour;
    uint8_t minute;
    uint8_t second;

    if ((line == NULL) || (line[0] == '\0'))
    {
        return;
    }

    if (strcmp(line, "AT") == 0)
    {
        UiRuntimeData_SendOk();
        return;
    }

    if (strcmp(line, "AT+PING") == 0)
    {
        UiUartLink_SendLine("+PONG:UI");
        UiRuntimeData_SendOk();
        return;
    }

    if (strcmp(line, "AT+HELP?") == 0)
    {
        UiRuntimeData_SendHelp();
        UiRuntimeData_SendOk();
        return;
    }

    if (strcmp(line, "AT+SNAP?") == 0)
    {
        UiRuntimeData_SendSnapshot();
        UiRuntimeData_SendOk();
        return;
    }

    if (strncmp(line, "AT+TIME=", 8U) == 0)
    {
        if (UiRuntimeData_ParseDateTime(line + 8U, &year, &month, &day, &hour, &minute, &second) == 0U)
        {
            UiRuntimeData_SendErr("TIME");
            return;
        }

        g_runtime_snapshot.year = year;
        g_runtime_snapshot.month = month;
        g_runtime_snapshot.day = day;
        g_runtime_snapshot.hour = hour;
        g_runtime_snapshot.minute = minute;
        g_runtime_snapshot.second = second;
        g_runtime_snapshot.weather_valid = 1U;
        UiRuntimeData_BumpSequence();
        UiRuntimeData_SendOk();
        return;
    }

    if (strncmp(line, "AT+CITY=", 8U) == 0)
    {
        UiRuntimeData_CopyText(g_runtime_snapshot.city, sizeof(g_runtime_snapshot.city), line + 8U);
        UiRuntimeData_BumpSequence();
        UiRuntimeData_SendOk();
        return;
    }

    if (strncmp(line, "AT+TEMP=", 8U) == 0)
    {
        UiRuntimeData_CopyText(g_runtime_snapshot.temperature, sizeof(g_runtime_snapshot.temperature), line + 8U);
        UiRuntimeData_BumpSequence();
        UiRuntimeData_SendOk();
        return;
    }

    if (strncmp(line, "AT+WEATHER=", 11U) == 0)
    {
        UiRuntimeData_CopyText(g_runtime_snapshot.climate, sizeof(g_runtime_snapshot.climate), line + 11U);
        UiRuntimeData_BumpSequence();
        UiRuntimeData_SendOk();
        return;
    }

    if (strncmp(line, "AT+UV=", 6U) == 0)
    {
        UiRuntimeData_CopyText(g_runtime_snapshot.uv, sizeof(g_runtime_snapshot.uv), line + 6U);
        UiRuntimeData_BumpSequence();
        UiRuntimeData_SendOk();
        return;
    }

    if (strncmp(line, "AT+WEAR=", 8U) == 0)
    {
        UiRuntimeData_CopyText(g_runtime_snapshot.dressing, sizeof(g_runtime_snapshot.dressing), line + 8U);
        UiRuntimeData_BumpSequence();
        UiRuntimeData_SendOk();
        return;
    }

    if (strncmp(line, "AT+WIFI=", 8U) == 0)
    {
        strncpy(work, line + 8U, sizeof(work) - 1U);
        work[sizeof(work) - 1U] = '\0';
        field_count = UiRuntimeData_SplitFields(work, '|', fields, 4U);
        if (field_count != 4U)
        {
            UiRuntimeData_SendErr("WIFI");
            return;
        }
        if (UiRuntimeData_ParseU8(fields[0], &value_u8) == 0U)
        {
            UiRuntimeData_SendErr("WIFI");
            return;
        }

        g_runtime_snapshot.wifi_connected = value_u8;
        UiRuntimeData_CopyText(g_runtime_snapshot.wifi_ssid, sizeof(g_runtime_snapshot.wifi_ssid), fields[1]);
        UiRuntimeData_CopyText(g_runtime_snapshot.web_mdns, sizeof(g_runtime_snapshot.web_mdns), fields[2]);
        UiRuntimeData_CopyText(g_runtime_snapshot.web_url, sizeof(g_runtime_snapshot.web_url), fields[3]);
        UiRuntimeData_BumpSequence();
        UiRuntimeData_SendOk();
        return;
    }

    if (strncmp(line, "AT+WIFISAVED=", 13U) == 0)
    {
        memset(g_runtime_snapshot.saved_wifi, 0, sizeof(g_runtime_snapshot.saved_wifi));
        g_runtime_snapshot.saved_count = 0U;
        strncpy(work, line + 13U, sizeof(work) - 1U);
        work[sizeof(work) - 1U] = '\0';
        field_count = UiRuntimeData_SplitFields(work, '|', fields, UI_RUNTIME_WIFI_SAVED_COUNT);
        for (value_u8 = 0U; value_u8 < field_count; value_u8++)
        {
            if ((fields[value_u8] != NULL) && (fields[value_u8][0] != '\0'))
            {
                UiRuntimeData_CopyText(g_runtime_snapshot.saved_wifi[g_runtime_snapshot.saved_count],
                                       sizeof(g_runtime_snapshot.saved_wifi[g_runtime_snapshot.saved_count]),
                                       fields[value_u8]);
                g_runtime_snapshot.saved_count++;
            }
        }
        UiRuntimeData_BumpSequence();
        UiRuntimeData_SendOk();
        return;
    }

    if (strncmp(line, "AT+WIFISCAN=", 12U) == 0)
    {
        memset(g_runtime_snapshot.scan_wifi, 0, sizeof(g_runtime_snapshot.scan_wifi));
        g_runtime_snapshot.scan_count = 0U;
        strncpy(work, line + 12U, sizeof(work) - 1U);
        work[sizeof(work) - 1U] = '\0';
        field_count = UiRuntimeData_SplitFields(work, '|', fields, UI_RUNTIME_WIFI_SCAN_COUNT);
        for (value_u8 = 0U; value_u8 < field_count; value_u8++)
        {
            if ((fields[value_u8] != NULL) && (fields[value_u8][0] != '\0'))
            {
                UiRuntimeData_CopyText(g_runtime_snapshot.scan_wifi[g_runtime_snapshot.scan_count],
                                       sizeof(g_runtime_snapshot.scan_wifi[g_runtime_snapshot.scan_count]),
                                       fields[value_u8]);
                g_runtime_snapshot.scan_count++;
            }
        }
        UiRuntimeData_BumpSequence();
        UiRuntimeData_SendOk();
        return;
    }

    if (strncmp(line, "AT+BTN=", 7U) == 0)
    {
        if (UiRuntimeData_ParseU8(line + 7U, &value_u8) == 0U)
        {
            UiRuntimeData_SendErr("BTN");
            return;
        }

        g_runtime_snapshot.button_mask = (uint8_t)(value_u8 &
                                                   (UI_RUNTIME_BUTTON_1_MASK |
                                                    UI_RUNTIME_BUTTON_2_MASK |
                                                    UI_RUNTIME_BUTTON_3_MASK |
                                                    UI_RUNTIME_BUTTON_4_MASK));
        UiRuntimeData_BumpSequence();
        UiRuntimeData_SendOk();
        return;
    }

    UiRuntimeData_SendErr("UNKNOWN");
}

static void UiRuntimeData_FlushTx(void)
{
    char line[UI_UART_LINE_MAX];
    char field1[UI_RUNTIME_TEXT_MAX];
    char field2[UI_RUNTIME_TEXT_MAX];

    if (g_pending_tx.ready != 0U)
    {
        if (UiUartLink_SendLine("+UI:READY=UART1|115200"))
        {
            g_pending_tx.ready = 0U;
        }
        return;
    }

    if (g_pending_tx.supply != 0U)
    {
        snprintf(line,
                 sizeof(line),
                 "+UI:SUPPLY=%s|%u|%u|%u",
                 UiRuntimeData_SupplyModeName(g_runtime_commands.supply_mode),
                 (unsigned int)g_runtime_commands.supply_output_enabled,
                 (unsigned int)g_runtime_commands.supply_voltage_centivolts,
                 (unsigned int)g_runtime_commands.supply_current_centiamps);
        if (UiUartLink_SendLine(line))
        {
            g_pending_tx.supply = 0U;
        }
        return;
    }

    if (g_pending_tx.load != 0U)
    {
        snprintf(line,
                 sizeof(line),
                 "+UI:LOAD=%s|%u|%u|%u|%u",
                 UiRuntimeData_LoadModeName(g_runtime_commands.load_mode),
                 (unsigned int)g_runtime_commands.load_output_enabled,
                 (unsigned int)g_runtime_commands.load_current_centiamps,
                 (unsigned int)g_runtime_commands.load_power_deciwatts,
                 (unsigned int)g_runtime_commands.load_resistance_deciohms);
        if (UiUartLink_SendLine(line))
        {
            g_pending_tx.load = 0U;
        }
        return;
    }

    if (g_pending_tx.button_event != 0U)
    {
        snprintf(line,
                 sizeof(line),
                 "+UI:BTN_EVENT=%u|%s",
                 (unsigned int)g_pending_tx.button_index,
                 (g_pending_tx.button_enabled != 0U) ? "ON" : "OFF");
        if (UiUartLink_SendLine(line))
        {
            g_pending_tx.button_event = 0U;
        }
        return;
    }

    if (g_pending_tx.button != 0U)
    {
        snprintf(line, sizeof(line), "+UI:BTN=%u", (unsigned int)g_runtime_snapshot.button_mask);
        if (UiUartLink_SendLine(line))
        {
            g_pending_tx.button = 0U;
        }
        return;
    }

    if (g_pending_tx.city != 0U)
    {
        UiRuntimeData_SanitizeField(field1, sizeof(field1), g_runtime_snapshot.city);
        snprintf(line, sizeof(line), "+UI:CITY=%s", field1);
        if (UiUartLink_SendLine(line))
        {
            g_pending_tx.city = 0U;
        }
        return;
    }

    if (g_pending_tx.wifi_scan != 0U)
    {
        if (UiUartLink_SendLine("+UI:WIFI_SCAN"))
        {
            g_pending_tx.wifi_scan = 0U;
        }
        return;
    }

    if (g_pending_tx.wifi_connect != 0U)
    {
        UiRuntimeData_SanitizeField(field1, sizeof(field1), g_pending_tx.wifi_ssid);
        UiRuntimeData_SanitizeField(field2, sizeof(field2), g_pending_tx.wifi_password);
        snprintf(line, sizeof(line), "+UI:WIFI_CONNECT=%s|%s", field1, field2);
        if (UiUartLink_SendLine(line))
        {
            g_pending_tx.wifi_connect = 0U;
            g_pending_tx.wifi_ssid[0] = '\0';
            g_pending_tx.wifi_password[0] = '\0';
        }
        return;
    }

    if (g_pending_tx.wifi_select != 0U)
    {
        UiRuntimeData_SanitizeField(field1, sizeof(field1), g_pending_tx.wifi_ssid);
        snprintf(line, sizeof(line), "+UI:WIFI_SELECT=%s", field1);
        if (UiUartLink_SendLine(line))
        {
            g_pending_tx.wifi_select = 0U;
            g_pending_tx.wifi_ssid[0] = '\0';
        }
        return;
    }

    if (g_pending_tx.wifi_forget != 0U)
    {
        UiRuntimeData_SanitizeField(field1, sizeof(field1), g_pending_tx.wifi_ssid);
        snprintf(line, sizeof(line), "+UI:WIFI_FORGET=%s", field1);
        if (UiUartLink_SendLine(line))
        {
            g_pending_tx.wifi_forget = 0U;
            g_pending_tx.wifi_ssid[0] = '\0';
        }
        return;
    }

    if (g_pending_tx.weather_refresh != 0U)
    {
        if (UiUartLink_SendLine("+UI:WEATHER_REFRESH"))
        {
            g_pending_tx.weather_refresh = 0U;
        }
    }
}

static void UiRuntimeData_SendOk(void)
{
    (void)UiUartLink_SendLine("OK");
}

static void UiRuntimeData_SendErr(const char *reason)
{
    char line[48];

    if ((reason == NULL) || (reason[0] == '\0'))
    {
        (void)UiUartLink_SendLine("ERR");
        return;
    }

    snprintf(line, sizeof(line), "ERR:%s", reason);
    (void)UiUartLink_SendLine(line);
}

static uint8_t UiRuntimeData_SplitFields(char *buffer, char delimiter, char **fields, uint8_t max_fields)
{
    uint8_t count = 0U;
    char *cursor = buffer;

    if ((buffer == NULL) || (fields == NULL) || (max_fields == 0U))
    {
        return 0U;
    }

    fields[count++] = cursor;
    while ((*cursor != '\0') && (count < max_fields))
    {
        if (*cursor == delimiter)
        {
            *cursor = '\0';
            fields[count++] = cursor + 1;
        }
        cursor++;
    }

    return count;
}

static void UiRuntimeData_SanitizeField(char *dst, size_t dst_size, const char *src)
{
    size_t index = 0U;

    if ((dst == NULL) || (dst_size == 0U))
    {
        return;
    }

    if (src == NULL)
    {
        dst[0] = '\0';
        return;
    }

    while ((*src != '\0') && (index < (dst_size - 1U)))
    {
        if ((*src == '|') || (*src == '\r') || (*src == '\n'))
        {
            dst[index++] = '/';
        }
        else
        {
            dst[index++] = *src;
        }
        src++;
    }

    dst[index] = '\0';
}

static const char *UiRuntimeData_SupplyModeName(uint8_t mode)
{
    return (mode == 0U) ? "CV" : "CC";
}

static const char *UiRuntimeData_LoadModeName(uint8_t mode)
{
    switch (mode)
    {
    case 0U: return "CC";
    case 1U: return "CP";
    default: return "CR";
    }
}

static uint8_t UiRuntimeData_ParseU8(const char *text, uint8_t *value)
{
    char *end_ptr;
    unsigned long parsed;

    if ((text == NULL) || (value == NULL) || (text[0] == '\0'))
    {
        return 0U;
    }

    parsed = strtoul(text, &end_ptr, 10);
    if ((*end_ptr != '\0') || (parsed > 255UL))
    {
        return 0U;
    }

    *value = (uint8_t)parsed;
    return 1U;
}

static uint8_t UiRuntimeData_ParseDateTime(const char *text,
                                           uint16_t *year,
                                           uint8_t *month,
                                           uint8_t *day,
                                           uint8_t *hour,
                                           uint8_t *minute,
                                           uint8_t *second)
{
    unsigned int y;
    unsigned int mo;
    unsigned int d;
    unsigned int h;
    unsigned int mi;
    unsigned int s;

    if ((text == NULL) || (year == NULL) || (month == NULL) || (day == NULL) ||
        (hour == NULL) || (minute == NULL) || (second == NULL))
    {
        return 0U;
    }

    if (sscanf(text, "%u,%u,%u,%u,%u,%u", &y, &mo, &d, &h, &mi, &s) != 6)
    {
        return 0U;
    }

    *year = (uint16_t)y;
    *month = (uint8_t)mo;
    *day = (uint8_t)d;
    *hour = (uint8_t)h;
    *minute = (uint8_t)mi;
    *second = (uint8_t)s;
    return 1U;
}

static void UiRuntimeData_SendHelp(void)
{
    (void)UiUartLink_SendLine("+HELP:AT");
    (void)UiUartLink_SendLine("+HELP:AT+PING");
    (void)UiUartLink_SendLine("+HELP:AT+SNAP?");
    (void)UiUartLink_SendLine("+HELP:AT+TIME=YYYY,MM,DD,HH,MM,SS");
    (void)UiUartLink_SendLine("+HELP:AT+CITY=text");
    (void)UiUartLink_SendLine("+HELP:AT+TEMP=text");
    (void)UiUartLink_SendLine("+HELP:AT+WEATHER=text");
    (void)UiUartLink_SendLine("+HELP:AT+UV=text");
    (void)UiUartLink_SendLine("+HELP:AT+WEAR=text");
    (void)UiUartLink_SendLine("+HELP:AT+WIFI=connected|ssid|mdns|url");
    (void)UiUartLink_SendLine("+HELP:AT+WIFISAVED=ssid1|ssid2");
    (void)UiUartLink_SendLine("+HELP:AT+WIFISCAN=ssid1|ssid2|ssid3");
    (void)UiUartLink_SendLine("+HELP:AT+BTN=mask");
    (void)UiUartLink_SendLine("+HELP:+UI:BTN_EVENT=index|ON/OFF");
}

static void UiRuntimeData_SendSnapshot(void)
{
    char line[UI_UART_LINE_MAX];
    char field1[UI_RUNTIME_TEXT_MAX];
    char field2[UI_RUNTIME_TEXT_MAX];
    char field3[UI_RUNTIME_TEXT_MAX];
    char field4[UI_RUNTIME_TEXT_MAX];
    char field5[UI_RUNTIME_TEXT_MAX];

    snprintf(line,
             sizeof(line),
             "+SNAP:TIME=%u,%u,%u,%u,%u,%u",
             (unsigned int)g_runtime_snapshot.year,
             (unsigned int)g_runtime_snapshot.month,
             (unsigned int)g_runtime_snapshot.day,
             (unsigned int)g_runtime_snapshot.hour,
             (unsigned int)g_runtime_snapshot.minute,
             (unsigned int)g_runtime_snapshot.second);
    (void)UiUartLink_SendLine(line);

    UiRuntimeData_SanitizeField(field1, sizeof(field1), g_runtime_snapshot.city);
    snprintf(line, sizeof(line), "+SNAP:CITY=%s", field1);
    (void)UiUartLink_SendLine(line);

    UiRuntimeData_SanitizeField(field1, sizeof(field1), g_runtime_snapshot.temperature);
    UiRuntimeData_SanitizeField(field2, sizeof(field2), g_runtime_snapshot.climate);
    UiRuntimeData_SanitizeField(field3, sizeof(field3), g_runtime_snapshot.uv);
    UiRuntimeData_SanitizeField(field4, sizeof(field4), g_runtime_snapshot.dressing);
    UiRuntimeData_SanitizeField(field5, sizeof(field5), g_runtime_snapshot.wifi_ssid);
    snprintf(line,
             sizeof(line),
             "+SNAP:ENV=%s|%s|%s|%s|%u|%s",
             field1,
             field2,
             field3,
             field4,
             (unsigned int)g_runtime_snapshot.wifi_connected,
             field5);
    (void)UiUartLink_SendLine(line);
}
