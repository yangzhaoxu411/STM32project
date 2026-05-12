#ifndef UI_RUNTIME_DATA_H
#define UI_RUNTIME_DATA_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define UI_RUNTIME_CITY_MAX            32U
#define UI_RUNTIME_TEMP_MAX            16U
#define UI_RUNTIME_CLIMATE_MAX         32U
#define UI_RUNTIME_TEXT_MAX            64U
#define UI_RUNTIME_WIFI_MAX            64U
#define UI_RUNTIME_WIFI_SLOT_MAX       33U
#define UI_RUNTIME_WIFI_SAVED_COUNT    2U
#define UI_RUNTIME_WIFI_SCAN_COUNT     3U
#define UI_RUNTIME_URL_MAX             96U

#define UI_RUNTIME_BUTTON_1_MASK       0x01U
#define UI_RUNTIME_BUTTON_2_MASK       0x02U
#define UI_RUNTIME_BUTTON_3_MASK       0x04U
#define UI_RUNTIME_BUTTON_4_MASK       0x08U

typedef struct
{
    uint8_t ready;
    uint8_t weather_valid;
    uint8_t wifi_connected;
    uint8_t button_mask;
    uint8_t saved_count;
    uint8_t scan_count;
    uint32_t sequence;
    uint16_t year;
    uint8_t month;
    uint8_t day;
    uint8_t hour;
    uint8_t minute;
    uint8_t second;
    char wifi_ssid[UI_RUNTIME_WIFI_MAX];
    char saved_wifi[UI_RUNTIME_WIFI_SAVED_COUNT][UI_RUNTIME_WIFI_SLOT_MAX];
    char scan_wifi[UI_RUNTIME_WIFI_SCAN_COUNT][UI_RUNTIME_WIFI_SLOT_MAX];
    char web_url[UI_RUNTIME_URL_MAX];
    char web_mdns[UI_RUNTIME_URL_MAX];
    char city[UI_RUNTIME_CITY_MAX];
    char temperature[UI_RUNTIME_TEMP_MAX];
    char climate[UI_RUNTIME_CLIMATE_MAX];
    char dressing[UI_RUNTIME_TEXT_MAX];
    char flu[UI_RUNTIME_TEXT_MAX];
    char uv[UI_RUNTIME_CLIMATE_MAX];
} UiRuntimeSnapshot;

void UiRuntimeData_Init(void);
void UiRuntimeData_Task(void);
void UiRuntimeData_GetSnapshot(UiRuntimeSnapshot *snapshot);
void UiRuntimeData_SetSupplyState(uint8_t mode,
                                  bool output_enabled,
                                  uint16_t voltage_centivolts,
                                  uint16_t current_centiamps);
void UiRuntimeData_SetLoadState(uint8_t mode,
                                bool output_enabled,
                                uint16_t current_centiamps,
                                uint16_t power_deciwatts,
                                uint16_t resistance_deciohms);
void UiRuntimeData_SetButtonMask(uint8_t button_mask);
void UiRuntimeData_ReportButtonEvent(uint8_t button_index, bool enabled);
void UiRuntimeData_SetCity(const char *city);
void UiRuntimeData_RequestWiFiScan(void);
void UiRuntimeData_RequestWiFiConnect(const char *ssid, const char *password);
void UiRuntimeData_RequestWiFiSelect(const char *ssid);
void UiRuntimeData_RequestWiFiForget(const char *ssid);
void UiRuntimeData_RequestWeatherRefresh(void);
void UiRuntimeData_CopyText(char *dst, size_t dst_size, const char *src);

#ifdef __cplusplus
}
#endif

#endif
