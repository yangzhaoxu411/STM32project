#include "esp01_hal_driver.h"
#include "power_link_debug.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void esp01_clear_state(ESP01_State *state);
static void esp01_copy_text(char *dst, size_t dst_size, const char *src);
static void esp01_url_encode(const char *src, char *dst, size_t dst_size);
static void esp01_url_decode(const char *src, char *dst, size_t dst_size);
static uint8_t esp01_split_csv(char *buffer, char *fields[], uint8_t max_fields);
static void esp01_trim(char *text);
static bool esp01_is_weather_line(uint8_t count, char *fields[]);
static void esp01_parse_line(ESP01_Handle *ctx, const char *line);
static void esp01_handle_wifi_line(ESP01_Handle *ctx, uint8_t count, char *fields[]);
static void esp01_handle_city_line(ESP01_Handle *ctx, uint8_t count, char *fields[]);
static void esp01_handle_btn_line(ESP01_Handle *ctx, uint8_t count, char *fields[]);
static void esp01_handle_device_line(ESP01_Handle *ctx, uint8_t count, char *fields[]);
static void esp01_handle_ack_line(ESP01_Handle *ctx, uint8_t count, char *fields[]);
static void esp01_handle_error_line(ESP01_Handle *ctx,
                                    uint8_t count,
                                    char *fields[],
                                    bool is_warn);
static void esp01_notify_state_changed(ESP01_Handle *ctx);
static HAL_StatusTypeDef esp01_send_formatted(ESP01_Handle *ctx, const char *format, ...);

void ESP01_Init(ESP01_Handle *ctx, UART_HandleTypeDef *huart)
{
    if (ctx == NULL)
    {
        return;
    }

    memset(ctx, 0, sizeof(*ctx));
    ctx->huart = huart;
    esp01_clear_state(&ctx->state);
}

void ESP01_SetCallbacks(ESP01_Handle *ctx, const ESP01_Callbacks *callbacks)
{
    if ((ctx == NULL) || (callbacks == NULL))
    {
        return;
    }

    ctx->callbacks = *callbacks;
}

HAL_StatusTypeDef ESP01_StartReceiveIT(ESP01_Handle *ctx)
{
    if ((ctx == NULL) || (ctx->huart == NULL))
    {
        return HAL_ERROR;
    }

    return HAL_UART_Receive_IT(ctx->huart, &ctx->rx_byte, 1U);
}

void ESP01_RxCpltCallback(ESP01_Handle *ctx, UART_HandleTypeDef *huart)
{
    if ((ctx == NULL) || (huart != ctx->huart))
    {
        return;
    }

    ESP01_InputByte(ctx, ctx->rx_byte);
    (void)HAL_UART_Receive_IT(ctx->huart, &ctx->rx_byte, 1U);
}

void ESP01_InputByte(ESP01_Handle *ctx, uint8_t byte)
{
    if (ctx == NULL)
    {
        return;
    }

    if (byte == '\r')
    {
        return;
    }

    if (byte == '\n')
    {
        ctx->rx_line[ctx->rx_len] = '\0';
        if (ctx->rx_len > 0U)
        {
            esp01_parse_line(ctx, ctx->rx_line);
        }
        ctx->rx_len = 0U;
        return;
    }

    if (ctx->rx_len >= (ESP01_RX_LINE_MAX - 1U))
    {
        ctx->rx_len = 0U;
        esp01_copy_text(ctx->state.last_error_group, sizeof(ctx->state.last_error_group), "uart");
        esp01_copy_text(ctx->state.last_error_reason, sizeof(ctx->state.last_error_reason), "line_overflow");
        esp01_copy_text(ctx->state.last_error_detail, sizeof(ctx->state.last_error_detail), "");
        if (ctx->callbacks.on_error != NULL)
        {
            ctx->callbacks.on_error(ctx,
                                    ctx->state.last_error_group,
                                    ctx->state.last_error_reason,
                                    ctx->state.last_error_detail);
        }
        return;
    }

    ctx->rx_line[ctx->rx_len++] = (char)byte;
}

void ESP01_Task(ESP01_Handle *ctx)
{
    uint8_t previous_stale;

    if (ctx == NULL)
    {
        return;
    }

    if (ctx->state.device.valid == 0U)
    {
        return;
    }

    previous_stale = ctx->state.device.stale;
    if ((HAL_GetTick() - ctx->state.device.last_update_tick) > ESP01_DEVICE_DATA_STALE_MS)
    {
        ctx->state.device.stale = 1U;
    }
    else
    {
        ctx->state.device.stale = 0U;
    }

    if (previous_stale != ctx->state.device.stale)
    {
        esp01_notify_state_changed(ctx);
    }
}

HAL_StatusTypeDef ESP01_SendRaw(ESP01_Handle *ctx, const char *raw_line)
{
    HAL_StatusTypeDef status;
    size_t len;

    if ((ctx == NULL) || (ctx->huart == NULL) || (raw_line == NULL))
    {
        return HAL_ERROR;
    }

    len = strlen(raw_line);
    status = HAL_UART_Transmit(ctx->huart, (uint8_t *)raw_line, (uint16_t)len, ESP01_UART_TX_TIMEOUT_MS);
    if (status != HAL_OK)
    {
        return status;
    }

    return HAL_UART_Transmit(ctx->huart, (uint8_t *)"\n", 1U, ESP01_UART_TX_TIMEOUT_MS);
}

HAL_StatusTypeDef ESP01_GetProto(ESP01_Handle *ctx)
{
    return ESP01_SendRaw(ctx, "GET_PROTO");
}

HAL_StatusTypeDef ESP01_GetStatus(ESP01_Handle *ctx)
{
    return ESP01_SendRaw(ctx, "GET_STATUS");
}

HAL_StatusTypeDef ESP01_GetCity(ESP01_Handle *ctx)
{
    return ESP01_SendRaw(ctx, "GET_CITY");
}

HAL_StatusTypeDef ESP01_GetDevice(ESP01_Handle *ctx)
{
    return ESP01_SendRaw(ctx, "GET_DEVICE");
}

HAL_StatusTypeDef ESP01_GetWeather(ESP01_Handle *ctx)
{
    return ESP01_SendRaw(ctx, "GET_WEATHER");
}

HAL_StatusTypeDef ESP01_GetWeb(ESP01_Handle *ctx)
{
    return ESP01_SendRaw(ctx, "GET_WEB");
}

HAL_StatusTypeDef ESP01_WiFiScan(ESP01_Handle *ctx)
{
    return ESP01_SendRaw(ctx, "WIFI_SCAN");
}

HAL_StatusTypeDef ESP01_WiFiList(ESP01_Handle *ctx)
{
    return ESP01_SendRaw(ctx, "WIFI_LIST");
}

HAL_StatusTypeDef ESP01_WiFiStatusCmd(ESP01_Handle *ctx)
{
    return ESP01_SendRaw(ctx, "WIFI_STATUS");
}

HAL_StatusTypeDef ESP01_SetCity(ESP01_Handle *ctx, const char *city)
{
    char encoded[ESP01_TEXT_MAX * 3U];

    if (city == NULL)
    {
        return HAL_ERROR;
    }

    esp01_url_encode(city, encoded, sizeof(encoded));
    return esp01_send_formatted(ctx, "SET_CITY,%s", encoded);
}

HAL_StatusTypeDef ESP01_SetButton(ESP01_Handle *ctx, uint8_t index, uint8_t state)
{
    if ((index < 1U) || (index > 3U))
    {
        return HAL_ERROR;
    }

    return esp01_send_formatted(ctx, "BTN,%u,%u", index, state ? 1U : 0U);
}

HAL_StatusTypeDef ESP01_SendDeviceMetric(ESP01_Handle *ctx, const char *key, const char *value)
{
    char encoded_value[ESP01_TEXT_MAX * 3U];

    if ((key == NULL) || (value == NULL))
    {
        return HAL_ERROR;
    }

    esp01_url_encode(value, encoded_value, sizeof(encoded_value));
    return esp01_send_formatted(ctx, "DEVICE,%s,%s", key, encoded_value);
}

HAL_StatusTypeDef ESP01_SendDeviceAll(ESP01_Handle *ctx,
                                      const char *load_temp,
                                      const char *load_power,
                                      const char *psu_voltage,
                                      const char *psu_current)
{
    if ((load_temp == NULL) || (load_power == NULL) || (psu_voltage == NULL) || (psu_current == NULL))
    {
        return HAL_ERROR;
    }

    return esp01_send_formatted(ctx,
                                "DEVICE_ALL,%s,%s,%s,%s",
                                load_temp,
                                load_power,
                                psu_voltage,
                                psu_current);
}

HAL_StatusTypeDef ESP01_WiFiConnect(ESP01_Handle *ctx, const char *ssid, const char *password)
{
    char enc_ssid[ESP01_SSID_MAX * 3U];
    char enc_password[ESP01_TEXT_MAX * 3U];

    if ((ssid == NULL) || (password == NULL))
    {
        return HAL_ERROR;
    }

    esp01_url_encode(ssid, enc_ssid, sizeof(enc_ssid));
    esp01_url_encode(password, enc_password, sizeof(enc_password));
    return esp01_send_formatted(ctx, "WIFI_CONNECT,%s,%s", enc_ssid, enc_password);
}

HAL_StatusTypeDef ESP01_WiFiSelect(ESP01_Handle *ctx, const char *ssid)
{
    char enc_ssid[ESP01_SSID_MAX * 3U];

    if (ssid == NULL)
    {
        return HAL_ERROR;
    }

    esp01_url_encode(ssid, enc_ssid, sizeof(enc_ssid));
    return esp01_send_formatted(ctx, "WIFI_SELECT,%s", enc_ssid);
}

HAL_StatusTypeDef ESP01_WiFiForget(ESP01_Handle *ctx, const char *ssid)
{
    char enc_ssid[ESP01_SSID_MAX * 3U];

    if (ssid == NULL)
    {
        return HAL_ERROR;
    }

    esp01_url_encode(ssid, enc_ssid, sizeof(enc_ssid));
    return esp01_send_formatted(ctx, "WIFI_FORGET,%s", enc_ssid);
}

static void esp01_clear_state(ESP01_State *state)
{
    if (state == NULL)
    {
        return;
    }

    memset(state, 0, sizeof(*state));
}

static void esp01_copy_text(char *dst, size_t dst_size, const char *src)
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

static void esp01_url_encode(const char *src, char *dst, size_t dst_size)
{
    static const char hex[] = "0123456789ABCDEF";
    size_t out = 0U;

    if ((src == NULL) || (dst == NULL) || (dst_size == 0U))
    {
        return;
    }

    while ((*src != '\0') && (out + 4U < dst_size))
    {
        unsigned char ch = (unsigned char)(*src++);
        if (isalnum(ch) || (ch == '-') || (ch == '_') || (ch == '.') || (ch == '~'))
        {
            dst[out++] = (char)ch;
        }
        else
        {
            dst[out++] = '%';
            dst[out++] = hex[(ch >> 4) & 0x0F];
            dst[out++] = hex[ch & 0x0F];
        }
    }

    dst[out] = '\0';
}

static void esp01_url_decode(const char *src, char *dst, size_t dst_size)
{
    size_t out = 0U;

    if ((src == NULL) || (dst == NULL) || (dst_size == 0U))
    {
        return;
    }

    while ((*src != '\0') && (out + 1U < dst_size))
    {
        if ((*src == '%') && isxdigit((unsigned char)src[1]) && isxdigit((unsigned char)src[2]))
        {
            char hex_buf[3];
            hex_buf[0] = src[1];
            hex_buf[1] = src[2];
            hex_buf[2] = '\0';
            dst[out++] = (char)strtol(hex_buf, NULL, 16);
            src += 3;
            continue;
        }

        if (*src == '+')
        {
            dst[out++] = ' ';
        }
        else
        {
            dst[out++] = *src;
        }

        src++;
    }

    dst[out] = '\0';
}

static uint8_t esp01_split_csv(char *buffer, char *fields[], uint8_t max_fields)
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
        if (*cursor == ',')
        {
            *cursor = '\0';
            fields[count++] = cursor + 1;
        }
        cursor++;
    }

    return count;
}

static void esp01_trim(char *text)
{
    char *start = text;
    char *end;

    if (text == NULL)
    {
        return;
    }

    while ((*start != '\0') && isspace((unsigned char)*start))
    {
        start++;
    }

    if (start != text)
    {
        memmove(text, start, strlen(start) + 1U);
    }

    end = text + strlen(text);
    while ((end > text) && isspace((unsigned char)*(end - 1)))
    {
        end--;
    }
    *end = '\0';
}

static bool esp01_is_weather_line(uint8_t count, char *fields[])
{
    if ((count < 6U) || (fields == NULL))
    {
        return false;
    }

    return (strlen(fields[0]) >= 10U) &&
           (strchr(fields[0], '-') != NULL) &&
           (strlen(fields[1]) >= 8U) &&
           (strchr(fields[1], ':') != NULL);
}

static void esp01_parse_line(ESP01_Handle *ctx, const char *line)
{
    char buffer[ESP01_RX_LINE_MAX];
    char *fields[12];
    uint8_t count;

    if ((ctx == NULL) || (line == NULL))
    {
        return;
    }

    esp01_copy_text(ctx->state.last_line, sizeof(ctx->state.last_line), line);
    if (ctx->callbacks.on_line != NULL)
    {
        ctx->callbacks.on_line(ctx, line);
    }

    esp01_copy_text(buffer, sizeof(buffer), line);
    esp01_trim(buffer);
    if (buffer[0] == '\0')
    {
        return;
    }

    count = esp01_split_csv(buffer, fields, (uint8_t)(sizeof(fields) / sizeof(fields[0])));

    if (esp01_is_weather_line(count, fields))
    {
        PowerLinkDebug_OnParsedLine(POWER_LINK_DEBUG_PARSE_WEATHER, line);
        ctx->state.weather.valid = 1U;
        esp01_copy_text(ctx->state.weather.date, sizeof(ctx->state.weather.date), fields[0]);
        esp01_copy_text(ctx->state.weather.time, sizeof(ctx->state.weather.time), fields[1]);
        esp01_copy_text(ctx->state.weather.temp, sizeof(ctx->state.weather.temp), fields[2]);

        if (count >= 7U)
        {
            esp01_copy_text(ctx->state.weather.climate, sizeof(ctx->state.weather.climate), fields[3]);
            esp01_copy_text(ctx->state.weather.dressing, sizeof(ctx->state.weather.dressing), fields[4]);
            esp01_copy_text(ctx->state.weather.uv, sizeof(ctx->state.weather.uv), fields[5]);
            esp01_copy_text(ctx->state.weather.flu, sizeof(ctx->state.weather.flu), fields[6]);
        }
        else
        {
            ctx->state.weather.climate[0] = '\0';
            esp01_copy_text(ctx->state.weather.dressing, sizeof(ctx->state.weather.dressing), fields[3]);
            esp01_copy_text(ctx->state.weather.uv, sizeof(ctx->state.weather.uv), fields[4]);
            esp01_copy_text(ctx->state.weather.flu, sizeof(ctx->state.weather.flu), fields[5]);
        }

        esp01_notify_state_changed(ctx);
        return;
    }

    if (strcmp(fields[0], "PROTO") == 0)
    {
        PowerLinkDebug_OnParsedLine(POWER_LINK_DEBUG_PARSE_PROTO, line);
        if (count >= 2U)
        {
            esp01_copy_text(ctx->state.version, sizeof(ctx->state.version), fields[1]);
            esp01_notify_state_changed(ctx);
        }
        return;
    }

    if (strcmp(fields[0], "ACK") == 0)
    {
        PowerLinkDebug_OnParsedLine(POWER_LINK_DEBUG_PARSE_ACK, line);
        esp01_handle_ack_line(ctx, count, fields);
        return;
    }

    if (strcmp(fields[0], "ERR") == 0)
    {
        PowerLinkDebug_OnParsedLine(POWER_LINK_DEBUG_PARSE_ERR, line);
        esp01_handle_error_line(ctx, count, fields, false);
        return;
    }

    if (strcmp(fields[0], "WARN") == 0)
    {
        PowerLinkDebug_OnParsedLine(POWER_LINK_DEBUG_PARSE_WARN, line);
        esp01_handle_error_line(ctx, count, fields, true);
        return;
    }

    if (strcmp(fields[0], "CITY") == 0)
    {
        PowerLinkDebug_OnParsedLine(POWER_LINK_DEBUG_PARSE_CITY, line);
        esp01_handle_city_line(ctx, count, fields);
        return;
    }

    if (strcmp(fields[0], "WIFI") == 0)
    {
        PowerLinkDebug_OnParsedLine(POWER_LINK_DEBUG_PARSE_WIFI, line);
        esp01_handle_wifi_line(ctx, count, fields);
        return;
    }

    if (strcmp(fields[0], "WEB") == 0)
    {
        PowerLinkDebug_OnParsedLine(POWER_LINK_DEBUG_PARSE_WEB, line);
        if ((count >= 3U) && (strcmp(fields[1], "URL") == 0))
        {
            esp01_copy_text(ctx->state.web_url, sizeof(ctx->state.web_url), fields[2]);
            esp01_notify_state_changed(ctx);
        }
        else if ((count >= 3U) && (strcmp(fields[1], "MDNS") == 0))
        {
            esp01_copy_text(ctx->state.web_mdns, sizeof(ctx->state.web_mdns), fields[2]);
            esp01_notify_state_changed(ctx);
        }
        return;
    }

    if (strcmp(fields[0], "BTN") == 0)
    {
        PowerLinkDebug_OnParsedLine(POWER_LINK_DEBUG_PARSE_BUTTON, line);
        esp01_handle_btn_line(ctx, count, fields);
        return;
    }

    if (strcmp(fields[0], "DEVICE_STATUS") == 0)
    {
        PowerLinkDebug_OnParsedLine(POWER_LINK_DEBUG_PARSE_DEVICE_STATUS, line);
        esp01_handle_device_line(ctx, count, fields);
        return;
    }

    PowerLinkDebug_OnParsedLine(POWER_LINK_DEBUG_PARSE_UNKNOWN, line);
}

static void esp01_handle_wifi_line(ESP01_Handle *ctx, uint8_t count, char *fields[])
{
    char decoded[ESP01_SSID_MAX];

    if ((ctx == NULL) || (count < 2U))
    {
        return;
    }

    if (strcmp(fields[1], "STATUS") == 0)
    {
        if ((count >= 5U) && (strcmp(fields[2], "CONNECTED") == 0))
        {
            ctx->state.wifi.connected = 1U;
            esp01_url_decode(fields[3], decoded, sizeof(decoded));
            esp01_copy_text(ctx->state.wifi.ssid, sizeof(ctx->state.wifi.ssid), decoded);
            esp01_copy_text(ctx->state.wifi.ip, sizeof(ctx->state.wifi.ip), fields[4]);
        }
        else
        {
            ctx->state.wifi.connected = 0U;
            ctx->state.wifi.ssid[0] = '\0';
            ctx->state.wifi.ip[0] = '\0';
        }
        esp01_notify_state_changed(ctx);
        return;
    }

    if (strcmp(fields[1], "SAVED_BEGIN") == 0)
    {
        ctx->state.saved_count = 0U;
        return;
    }

    if ((strcmp(fields[1], "SAVED") == 0) && (count >= 5U))
    {
        uint8_t index = ctx->state.saved_count;
        if (index < ESP01_WIFI_SAVED_MAX)
        {
            esp01_url_decode(fields[3], decoded, sizeof(decoded));
            esp01_copy_text(ctx->state.saved[index].ssid, sizeof(ctx->state.saved[index].ssid), decoded);
            ctx->state.saved[index].is_primary = (uint8_t)atoi(fields[4]);
            ctx->state.saved_count++;
        }
        return;
    }

    if (strcmp(fields[1], "SAVED_DONE") == 0)
    {
        esp01_notify_state_changed(ctx);
        return;
    }

    if (strcmp(fields[1], "SCAN_BEGIN") == 0)
    {
        ctx->state.scan_count = 0U;
        return;
    }

    if ((strcmp(fields[1], "AP") == 0) && (count >= 7U))
    {
        uint8_t index = ctx->state.scan_count;
        if (index < ESP01_WIFI_SCAN_MAX)
        {
            esp01_url_decode(fields[3], decoded, sizeof(decoded));
            esp01_copy_text(ctx->state.scan[index].ssid, sizeof(ctx->state.scan[index].ssid), decoded);
            ctx->state.scan[index].rssi = (int16_t)atoi(fields[4]);
            esp01_copy_text(ctx->state.scan[index].encryption,
                            sizeof(ctx->state.scan[index].encryption),
                            fields[5]);
            ctx->state.scan[index].is_saved = (uint8_t)atoi(fields[6]);
            ctx->state.scan_count++;
        }
        return;
    }

    if (strcmp(fields[1], "SCAN_DONE") == 0)
    {
        esp01_notify_state_changed(ctx);
        return;
    }

    if ((strcmp(fields[1], "FORGOT") == 0) && (count >= 3U))
    {
        esp01_url_decode(fields[2], decoded, sizeof(decoded));
        (void)decoded;
        esp01_notify_state_changed(ctx);
    }
}

static void esp01_handle_city_line(ESP01_Handle *ctx, uint8_t count, char *fields[])
{
    char decoded[ESP01_TEXT_MAX];

    if ((ctx == NULL) || (count < 3U))
    {
        return;
    }

    esp01_url_decode(fields[2], decoded, sizeof(decoded));
    esp01_copy_text(ctx->state.city, sizeof(ctx->state.city), decoded);
    esp01_notify_state_changed(ctx);
}

static void esp01_handle_btn_line(ESP01_Handle *ctx, uint8_t count, char *fields[])
{
    uint8_t index;
    uint8_t value;

    if ((ctx == NULL) || (count < 3U))
    {
        return;
    }

    index = (uint8_t)atoi(fields[1]);
    value = (uint8_t)atoi(fields[2]);

    if (index == 1U)
    {
        ctx->state.buttons.key1 = value;
    }
    else if (index == 2U)
    {
        ctx->state.buttons.key2 = value;
    }
    else if (index == 3U)
    {
        ctx->state.buttons.key3 = value;
    }
    else
    {
        return;
    }

    esp01_notify_state_changed(ctx);
}

static void esp01_handle_device_line(ESP01_Handle *ctx, uint8_t count, char *fields[])
{
    char updated_at[24];

    if ((ctx == NULL) || (count < 5U))
    {
        return;
    }

    ctx->state.device.valid = 1U;
    esp01_copy_text(ctx->state.device.load_temp, sizeof(ctx->state.device.load_temp), fields[1]);
    esp01_copy_text(ctx->state.device.load_power, sizeof(ctx->state.device.load_power), fields[2]);
    esp01_copy_text(ctx->state.device.psu_voltage, sizeof(ctx->state.device.psu_voltage), fields[3]);
    esp01_copy_text(ctx->state.device.psu_current, sizeof(ctx->state.device.psu_current), fields[4]);

    if (count >= 6U)
    {
        esp01_url_decode(fields[5], updated_at, sizeof(updated_at));
        esp01_copy_text(ctx->state.device.updated_at, sizeof(ctx->state.device.updated_at), updated_at);
    }

    if (count >= 7U)
    {
        ctx->state.device.stale = (uint8_t)atoi(fields[6]);
    }
    else
    {
        ctx->state.device.stale = 0U;
    }

    ctx->state.device.last_update_tick = HAL_GetTick();
    esp01_notify_state_changed(ctx);
}

static void esp01_handle_ack_line(ESP01_Handle *ctx, uint8_t count, char *fields[])
{
    if ((ctx == NULL) || (count < 2U))
    {
        return;
    }

    esp01_copy_text(ctx->state.last_ack, sizeof(ctx->state.last_ack), fields[1]);
    if (ctx->callbacks.on_ack != NULL)
    {
        ctx->callbacks.on_ack(ctx, ctx->state.last_ack);
    }
}

static void esp01_handle_error_line(ESP01_Handle *ctx,
                                    uint8_t count,
                                    char *fields[],
                                    bool is_warn)
{
    char *group_dst;
    char *reason_dst;
    char *detail_dst;
    size_t group_len;
    size_t reason_len;
    size_t detail_len;

    if ((ctx == NULL) || (count < 3U))
    {
        return;
    }

    if (is_warn)
    {
        group_dst = ctx->state.last_warn_group;
        reason_dst = ctx->state.last_warn_reason;
        detail_dst = ctx->state.last_warn_detail;
        group_len = sizeof(ctx->state.last_warn_group);
        reason_len = sizeof(ctx->state.last_warn_reason);
        detail_len = sizeof(ctx->state.last_warn_detail);
    }
    else
    {
        group_dst = ctx->state.last_error_group;
        reason_dst = ctx->state.last_error_reason;
        detail_dst = ctx->state.last_error_detail;
        group_len = sizeof(ctx->state.last_error_group);
        reason_len = sizeof(ctx->state.last_error_reason);
        detail_len = sizeof(ctx->state.last_error_detail);
    }

    esp01_copy_text(group_dst, group_len, fields[1]);
    esp01_copy_text(reason_dst, reason_len, fields[2]);
    if (count >= 4U)
    {
        esp01_copy_text(detail_dst, detail_len, fields[3]);
    }
    else
    {
        esp01_copy_text(detail_dst, detail_len, "");
    }

    if ((!is_warn) && (ctx->callbacks.on_error != NULL))
    {
        ctx->callbacks.on_error(ctx, group_dst, reason_dst, detail_dst);
    }

    if (is_warn && (ctx->callbacks.on_warn != NULL))
    {
        ctx->callbacks.on_warn(ctx, group_dst, reason_dst, detail_dst);
    }
}

static void esp01_notify_state_changed(ESP01_Handle *ctx)
{
    if ((ctx != NULL) && (ctx->callbacks.on_state_changed != NULL))
    {
        ctx->callbacks.on_state_changed(ctx);
    }
}

static HAL_StatusTypeDef esp01_send_formatted(ESP01_Handle *ctx, const char *format, ...)
{
    char buffer[ESP01_RX_LINE_MAX];
    va_list args;
    int len;

    if ((ctx == NULL) || (format == NULL))
    {
        return HAL_ERROR;
    }

    va_start(args, format);
    len = vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);

    if ((len < 0) || ((size_t)len >= sizeof(buffer)))
    {
        return HAL_ERROR;
    }

    return ESP01_SendRaw(ctx, buffer);
}
