#ifndef SCREEN_SYNC_PROTOCOL_H
#define SCREEN_SYNC_PROTOCOL_H

#include <stdint.h>
#include <string.h>

#define SCREEN_SYNC_I2C_ADDR           0x12U
#define SCREEN_SYNC_MAGIC              0x5359434EU
#define SCREEN_SYNC_VERSION            0x0002U
#define SCREEN_CTRL_I2C_ADDR           0x13U
#define SCREEN_CTRL_MAGIC              0x5343544CU
#define SCREEN_CTRL_VERSION            0x0002U
#define SCREEN_CTRL_SIGNAL_MIN_HZ      100U
#define SCREEN_CTRL_SIGNAL_MAX_HZ      50000U
#define SCREEN_SYNC_CITY_MAX           32U
#define SCREEN_SYNC_TEMP_MAX           16U
#define SCREEN_SYNC_CLIMATE_MAX        32U
#define SCREEN_SYNC_TEXT_MAX           64U
#define SCREEN_SYNC_WIFI_MAX           64U
#define SCREEN_SYNC_WIFI_SLOT_MAX      33U
#define SCREEN_SYNC_WIFI_SAVED_COUNT   2U
#define SCREEN_SYNC_WIFI_SCAN_COUNT    3U
#define SCREEN_SYNC_URL_MAX            96U
#define SCREEN_CTRL_TEXT_MAX           64U

#define SCREEN_CTRL_BUTTON_1_MASK      0x01U
#define SCREEN_CTRL_BUTTON_2_MASK      0x02U
#define SCREEN_CTRL_BUTTON_3_MASK      0x04U

#if defined(__GNUC__)
#define SCREEN_SYNC_PACKED __attribute__((packed))
#else
#define SCREEN_SYNC_PACKED
#pragma pack(push, 1)
#endif

typedef struct SCREEN_SYNC_PACKED
{
    uint32_t magic;
    uint16_t version;
    uint16_t payload_size;
    uint32_t sequence;
    uint16_t year;
    uint8_t month;
    uint8_t day;
    uint8_t hour;
    uint8_t minute;
    uint8_t second;
    uint8_t weather_valid;
    uint8_t wifi_connected;
    uint8_t button_mask;
    uint8_t saved_count;
    uint8_t scan_count;
    char wifi_ssid[SCREEN_SYNC_WIFI_MAX];
    char saved_wifi[SCREEN_SYNC_WIFI_SAVED_COUNT][SCREEN_SYNC_WIFI_SLOT_MAX];
    char scan_wifi[SCREEN_SYNC_WIFI_SCAN_COUNT][SCREEN_SYNC_WIFI_SLOT_MAX];
    char web_url[SCREEN_SYNC_URL_MAX];
    char web_mdns[SCREEN_SYNC_URL_MAX];
    char city[SCREEN_SYNC_CITY_MAX];
    char temperature[SCREEN_SYNC_TEMP_MAX];
    char climate[SCREEN_SYNC_CLIMATE_MAX];
    char dressing[SCREEN_SYNC_TEXT_MAX];
    char flu[SCREEN_SYNC_TEXT_MAX];
    char uv[SCREEN_SYNC_CLIMATE_MAX];
    uint16_t checksum;
} ScreenSyncPacket;

typedef enum
{
    SCREEN_CTRL_SIGNAL_SQUARE = 1U,
    SCREEN_CTRL_SIGNAL_TRIANGLE = 2U,
    SCREEN_CTRL_SIGNAL_SINE = 3U,
    SCREEN_CTRL_SIGNAL_SAW_UP = 4U,
    SCREEN_CTRL_SIGNAL_SAW_DOWN = 5U,
    SCREEN_CTRL_SIGNAL_PULSE = 6U,
    SCREEN_CTRL_SIGNAL_TRAPEZOID = 7U,
    SCREEN_CTRL_SIGNAL_STAIR = 8U,
    SCREEN_CTRL_SIGNAL_HALF_RECTIFIED = 9U,
    SCREEN_CTRL_SIGNAL_FULL_RECTIFIED = 10U,
    SCREEN_CTRL_SIGNAL_EXP_RISE = 11U,
    SCREEN_CTRL_SIGNAL_EXP_DECAY = 12U,
    SCREEN_CTRL_SIGNAL_NOISE = 13U,
    SCREEN_CTRL_SIGNAL_ARBITRARY = 14U
} ScreenControlSignalType;

typedef enum
{
    SCREEN_CTRL_ACTION_NONE = 0U,
    SCREEN_CTRL_ACTION_SET_CITY = 1U,
    SCREEN_CTRL_ACTION_WIFI_SCAN = 2U,
    SCREEN_CTRL_ACTION_WIFI_CONNECT = 3U,
    SCREEN_CTRL_ACTION_WIFI_SELECT = 4U,
    SCREEN_CTRL_ACTION_WIFI_FORGET = 5U,
    SCREEN_CTRL_ACTION_REFRESH_WEATHER = 6U
} ScreenControlActionType;

typedef struct SCREEN_SYNC_PACKED
{
    uint32_t magic;
    uint16_t version;
    uint16_t payload_size;
    uint32_t sequence;
    uint8_t signal_type;
    uint8_t signal_enabled;
    uint8_t supply_mode;
    uint8_t supply_output_enabled;
    uint8_t load_mode;
    uint8_t load_output_enabled;
    uint8_t button_mask;
    uint8_t action_type;
    uint32_t frequency_hz;
    uint16_t supply_voltage_centivolts;
    uint16_t supply_current_centiamps;
    uint16_t load_current_centiamps;
    uint16_t load_power_deciwatts;
    uint16_t load_resistance_deciohms;
    char text1[SCREEN_CTRL_TEXT_MAX];
    char text2[SCREEN_CTRL_TEXT_MAX];
    uint16_t checksum;
} ScreenControlPacket;

#if !defined(__GNUC__)
#pragma pack(pop)
#endif

static inline void ScreenSync_CopyText(char *dst, size_t dst_size, const char *src)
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

static inline void ScreenSync_InitPacket(ScreenSyncPacket *packet)
{
    if (packet == NULL)
    {
        return;
    }

    memset(packet, 0, sizeof(*packet));
    packet->magic = SCREEN_SYNC_MAGIC;
    packet->version = SCREEN_SYNC_VERSION;
    packet->payload_size = (uint16_t)sizeof(ScreenSyncPacket);
}

static inline uint16_t ScreenSync_CalcChecksum(const ScreenSyncPacket *packet)
{
    const uint8_t *bytes;
    uint32_t sum = 0U;
    uint16_t index;

    if (packet == NULL)
    {
        return 0U;
    }

    bytes = (const uint8_t *)packet;
    for (index = 0U; index < (uint16_t)(sizeof(ScreenSyncPacket) - sizeof(packet->checksum)); index++)
    {
        sum += bytes[index];
    }

    return (uint16_t)(sum & 0xFFFFU);
}

static inline void ScreenSync_Seal(ScreenSyncPacket *packet)
{
    if (packet == NULL)
    {
        return;
    }

    packet->magic = SCREEN_SYNC_MAGIC;
    packet->version = SCREEN_SYNC_VERSION;
    packet->payload_size = (uint16_t)sizeof(ScreenSyncPacket);
    packet->checksum = 0U;
    packet->checksum = ScreenSync_CalcChecksum(packet);
}

static inline uint8_t ScreenSync_Validate(const ScreenSyncPacket *packet)
{
    if (packet == NULL)
    {
        return 0U;
    }

    if ((packet->magic != SCREEN_SYNC_MAGIC) ||
        (packet->version != SCREEN_SYNC_VERSION) ||
        (packet->payload_size != (uint16_t)sizeof(ScreenSyncPacket)))
    {
        return 0U;
    }

    return (uint8_t)(ScreenSync_CalcChecksum(packet) == packet->checksum);
}

static inline void ScreenControl_InitPacket(ScreenControlPacket *packet)
{
    if (packet == NULL)
    {
        return;
    }

    memset(packet, 0, sizeof(*packet));
    packet->magic = SCREEN_CTRL_MAGIC;
    packet->version = SCREEN_CTRL_VERSION;
    packet->payload_size = (uint16_t)sizeof(ScreenControlPacket);
}

static inline uint16_t ScreenControl_CalcChecksum(const ScreenControlPacket *packet)
{
    const uint8_t *bytes;
    uint32_t sum = 0U;
    uint16_t index;

    if (packet == NULL)
    {
        return 0U;
    }

    bytes = (const uint8_t *)packet;
    for (index = 0U; index < (uint16_t)(sizeof(ScreenControlPacket) - sizeof(packet->checksum)); index++)
    {
        sum += bytes[index];
    }

    return (uint16_t)(sum & 0xFFFFU);
}

static inline void ScreenControl_Seal(ScreenControlPacket *packet)
{
    if (packet == NULL)
    {
        return;
    }

    packet->magic = SCREEN_CTRL_MAGIC;
    packet->version = SCREEN_CTRL_VERSION;
    packet->payload_size = (uint16_t)sizeof(ScreenControlPacket);
    packet->checksum = 0U;
    packet->checksum = ScreenControl_CalcChecksum(packet);
}

static inline uint8_t ScreenControl_Validate(const ScreenControlPacket *packet)
{
    if (packet == NULL)
    {
        return 0U;
    }

    if ((packet->magic != SCREEN_CTRL_MAGIC) ||
        (packet->version != SCREEN_CTRL_VERSION) ||
        (packet->payload_size != (uint16_t)sizeof(ScreenControlPacket)))
    {
        return 0U;
    }

    return (uint8_t)(ScreenControl_CalcChecksum(packet) == packet->checksum);
}

#endif
