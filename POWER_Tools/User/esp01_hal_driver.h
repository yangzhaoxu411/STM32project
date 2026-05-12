#ifndef ESP01_HAL_DRIVER_H
#define ESP01_HAL_DRIVER_H

#include "main.h"

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ESP01_RX_LINE_MAX              320U
#define ESP01_TEXT_MAX                 96U
#define ESP01_SSID_MAX                 64U
#define ESP01_URL_MAX                  96U
#define ESP01_IP_MAX                   20U
#define ESP01_WIFI_SCAN_MAX            16U
#define ESP01_WIFI_SAVED_MAX           8U
#define ESP01_PROTOCOL_MAX             8U
#define ESP01_FIELD_MAX                24U
#define ESP01_UART_TX_TIMEOUT_MS       200U
#define ESP01_DEVICE_DATA_STALE_MS     30000UL

typedef struct
{
    char ssid[ESP01_SSID_MAX];
    uint8_t is_primary;
} ESP01_SavedWiFi;

typedef struct
{
    char ssid[ESP01_SSID_MAX];
    int16_t rssi;
    char encryption[16];
    uint8_t is_saved;
} ESP01_ScanWiFi;

typedef struct
{
    uint8_t connected;
    char ssid[ESP01_SSID_MAX];
    char ip[ESP01_IP_MAX];
} ESP01_WiFiStatus;

typedef struct
{
    uint8_t valid;
    char date[16];
    char time[16];
    char temp[16];
    char climate[ESP01_TEXT_MAX];
    char dressing[ESP01_TEXT_MAX];
    char uv[ESP01_TEXT_MAX];
    char flu[ESP01_TEXT_MAX];
} ESP01_WeatherState;

typedef struct
{
    uint8_t valid;
    uint8_t stale;
    char load_temp[16];
    char load_power[16];
    char psu_voltage[16];
    char psu_current[16];
    char updated_at[24];
    uint32_t last_update_tick;
} ESP01_DeviceState;

typedef struct
{
    uint8_t key1;
    uint8_t key2;
    uint8_t key3;
} ESP01_ButtonState;

typedef struct
{
    char version[ESP01_PROTOCOL_MAX];
    char city[ESP01_TEXT_MAX];
    char web_url[ESP01_URL_MAX];
    char web_mdns[ESP01_URL_MAX];
    ESP01_WiFiStatus wifi;
    ESP01_ButtonState buttons;
    ESP01_WeatherState weather;
    ESP01_DeviceState device;
    ESP01_SavedWiFi saved[ESP01_WIFI_SAVED_MAX];
    uint8_t saved_count;
    ESP01_ScanWiFi scan[ESP01_WIFI_SCAN_MAX];
    uint8_t scan_count;
    char last_ack[ESP01_FIELD_MAX];
    char last_error_group[ESP01_FIELD_MAX];
    char last_error_reason[ESP01_FIELD_MAX];
    char last_error_detail[ESP01_TEXT_MAX];
    char last_warn_group[ESP01_FIELD_MAX];
    char last_warn_reason[ESP01_FIELD_MAX];
    char last_warn_detail[ESP01_TEXT_MAX];
    char last_line[ESP01_RX_LINE_MAX];
} ESP01_State;

struct ESP01_Handle;

typedef void (*ESP01_LineCallback)(struct ESP01_Handle *ctx, const char *line);
typedef void (*ESP01_AckCallback)(struct ESP01_Handle *ctx, const char *command);
typedef void (*ESP01_ErrorCallback)(struct ESP01_Handle *ctx,
                                    const char *group,
                                    const char *reason,
                                    const char *detail);
typedef void (*ESP01_StateCallback)(struct ESP01_Handle *ctx);

typedef struct
{
    ESP01_LineCallback on_line;
    ESP01_AckCallback on_ack;
    ESP01_ErrorCallback on_error;
    ESP01_ErrorCallback on_warn;
    ESP01_StateCallback on_state_changed;
} ESP01_Callbacks;

typedef struct ESP01_Handle
{
    UART_HandleTypeDef *huart;
    uint8_t rx_byte;
    char rx_line[ESP01_RX_LINE_MAX];
    uint16_t rx_len;
    ESP01_State state;
    ESP01_Callbacks callbacks;
} ESP01_Handle;

void ESP01_Init(ESP01_Handle *ctx, UART_HandleTypeDef *huart);
void ESP01_SetCallbacks(ESP01_Handle *ctx, const ESP01_Callbacks *callbacks);
HAL_StatusTypeDef ESP01_StartReceiveIT(ESP01_Handle *ctx);
void ESP01_RxCpltCallback(ESP01_Handle *ctx, UART_HandleTypeDef *huart);
void ESP01_InputByte(ESP01_Handle *ctx, uint8_t byte);
void ESP01_Task(ESP01_Handle *ctx);

HAL_StatusTypeDef ESP01_SendRaw(ESP01_Handle *ctx, const char *raw_line);
HAL_StatusTypeDef ESP01_GetProto(ESP01_Handle *ctx);
HAL_StatusTypeDef ESP01_GetStatus(ESP01_Handle *ctx);
HAL_StatusTypeDef ESP01_GetCity(ESP01_Handle *ctx);
HAL_StatusTypeDef ESP01_GetDevice(ESP01_Handle *ctx);
HAL_StatusTypeDef ESP01_GetWeather(ESP01_Handle *ctx);
HAL_StatusTypeDef ESP01_GetWeb(ESP01_Handle *ctx);
HAL_StatusTypeDef ESP01_WiFiScan(ESP01_Handle *ctx);
HAL_StatusTypeDef ESP01_WiFiList(ESP01_Handle *ctx);
HAL_StatusTypeDef ESP01_WiFiStatusCmd(ESP01_Handle *ctx);
HAL_StatusTypeDef ESP01_SetCity(ESP01_Handle *ctx, const char *city);
HAL_StatusTypeDef ESP01_SetButton(ESP01_Handle *ctx, uint8_t index, uint8_t state);
HAL_StatusTypeDef ESP01_SendDeviceMetric(ESP01_Handle *ctx, const char *key, const char *value);
HAL_StatusTypeDef ESP01_SendDeviceAll(ESP01_Handle *ctx,
                                      const char *load_temp,
                                      const char *load_power,
                                      const char *psu_voltage,
                                      const char *psu_current);
HAL_StatusTypeDef ESP01_WiFiConnect(ESP01_Handle *ctx, const char *ssid, const char *password);
HAL_StatusTypeDef ESP01_WiFiSelect(ESP01_Handle *ctx, const char *ssid);
HAL_StatusTypeDef ESP01_WiFiForget(ESP01_Handle *ctx, const char *ssid);

#ifdef __cplusplus
}
#endif

#endif
