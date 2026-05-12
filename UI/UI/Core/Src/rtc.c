#include "rtc.h"

#define RTC_SERVICE_BKP_MAGIC 0x5343524EU

RTC_HandleTypeDef hrtc;

static uint8_t RTC_Service_CalcWeekDay(uint16_t year, uint8_t month, uint8_t day);
static uint8_t RTC_Service_IsValidDateTime(uint16_t year,
                                           uint8_t month,
                                           uint8_t day,
                                           uint8_t hour,
                                           uint8_t minute,
                                           uint8_t second);

void MX_RTC_Init(void)
{
  hrtc.Instance = RTC;
  hrtc.Init.HourFormat = RTC_HOURFORMAT_24;
  hrtc.Init.AsynchPrediv = 127U;
  hrtc.Init.SynchPrediv = 249U;
  hrtc.Init.OutPut = RTC_OUTPUT_DISABLE;
  hrtc.Init.OutPutPolarity = RTC_OUTPUT_POLARITY_HIGH;
  hrtc.Init.OutPutType = RTC_OUTPUT_TYPE_OPENDRAIN;

  if (HAL_RTC_Init(&hrtc) != HAL_OK)
  {
    Error_Handler();
  }
}

void RTC_Service_InitDefaults(void)
{
  RTC_TimeTypeDef sTime = {0};
  RTC_DateTypeDef sDate = {0};

  if (HAL_RTCEx_BKUPRead(&hrtc, RTC_BKP_DR0) == RTC_SERVICE_BKP_MAGIC)
  {
    return;
  }

  sTime.Hours = 0U;
  sTime.Minutes = 0U;
  sTime.Seconds = 0U;
  sTime.DayLightSaving = RTC_DAYLIGHTSAVING_NONE;
  sTime.StoreOperation = RTC_STOREOPERATION_RESET;

  sDate.Year = 26U;
  sDate.Month = RTC_MONTH_MARCH;
  sDate.Date = 1U;
  sDate.WeekDay = RTC_Service_CalcWeekDay(2026U, 3U, 1U);

  if (HAL_RTC_SetTime(&hrtc, &sTime, RTC_FORMAT_BIN) != HAL_OK)
  {
    Error_Handler();
  }

  if (HAL_RTC_SetDate(&hrtc, &sDate, RTC_FORMAT_BIN) != HAL_OK)
  {
    Error_Handler();
  }

  HAL_RTCEx_BKUPWrite(&hrtc, RTC_BKP_DR0, RTC_SERVICE_BKP_MAGIC);
}

HAL_StatusTypeDef RTC_Service_ApplyDateTime(uint16_t year,
                                            uint8_t month,
                                            uint8_t day,
                                            uint8_t hour,
                                            uint8_t minute,
                                            uint8_t second)
{
  RTC_TimeTypeDef sTime = {0};
  RTC_DateTypeDef sDate = {0};

  if (RTC_Service_IsValidDateTime(year,
                                  month,
                                  day,
                                  hour,
                                  minute,
                                  second) == 0U)
  {
    return HAL_ERROR;
  }

  sTime.Hours = hour;
  sTime.Minutes = minute;
  sTime.Seconds = second;
  sTime.DayLightSaving = RTC_DAYLIGHTSAVING_NONE;
  sTime.StoreOperation = RTC_STOREOPERATION_RESET;

  sDate.Year = (uint8_t)(year - 2000U);
  sDate.Month = month;
  sDate.Date = day;
  sDate.WeekDay = RTC_Service_CalcWeekDay(year, month, day);

  if (HAL_RTC_SetTime(&hrtc, &sTime, RTC_FORMAT_BIN) != HAL_OK)
  {
    return HAL_ERROR;
  }

  if (HAL_RTC_SetDate(&hrtc, &sDate, RTC_FORMAT_BIN) != HAL_OK)
  {
    return HAL_ERROR;
  }

  HAL_RTCEx_BKUPWrite(&hrtc, RTC_BKP_DR0, RTC_SERVICE_BKP_MAGIC);
  return HAL_OK;
}

uint8_t RTC_Service_ReadDateTime(uint16_t *year,
                                 uint8_t *month,
                                 uint8_t *day,
                                 uint8_t *hour,
                                 uint8_t *minute,
                                 uint8_t *second)
{
  RTC_TimeTypeDef sTime = {0};
  RTC_DateTypeDef sDate = {0};

  if ((year == NULL) || (month == NULL) || (day == NULL) ||
      (hour == NULL) || (minute == NULL) || (second == NULL))
  {
    return 0U;
  }

  if (HAL_RTC_GetTime(&hrtc, &sTime, RTC_FORMAT_BIN) != HAL_OK)
  {
    return 0U;
  }

  if (HAL_RTC_GetDate(&hrtc, &sDate, RTC_FORMAT_BIN) != HAL_OK)
  {
    return 0U;
  }

  *year = (uint16_t)(2000U + sDate.Year);
  *month = sDate.Month;
  *day = sDate.Date;
  *hour = sTime.Hours;
  *minute = sTime.Minutes;
  *second = sTime.Seconds;
  return 1U;
}

static uint8_t RTC_Service_CalcWeekDay(uint16_t year, uint8_t month, uint8_t day)
{
  static const uint8_t offset[] = {0U, 3U, 2U, 5U, 0U, 3U, 5U, 1U, 4U, 6U, 2U, 4U};
  uint16_t adjusted_year = year;
  uint8_t dow;

  if ((month == 0U) || (month > 12U))
  {
    return RTC_WEEKDAY_MONDAY;
  }

  if (month < 3U)
  {
    adjusted_year--;
  }

  dow = (uint8_t)((adjusted_year +
                   (adjusted_year / 4U) -
                   (adjusted_year / 100U) +
                   (adjusted_year / 400U) +
                   offset[month - 1U] +
                   day) % 7U);

  switch (dow)
  {
    case 0U: return RTC_WEEKDAY_SUNDAY;
    case 1U: return RTC_WEEKDAY_MONDAY;
    case 2U: return RTC_WEEKDAY_TUESDAY;
    case 3U: return RTC_WEEKDAY_WEDNESDAY;
    case 4U: return RTC_WEEKDAY_THURSDAY;
    case 5U: return RTC_WEEKDAY_FRIDAY;
    default: return RTC_WEEKDAY_SATURDAY;
  }
}

static uint8_t RTC_Service_IsValidDateTime(uint16_t year,
                                           uint8_t month,
                                           uint8_t day,
                                           uint8_t hour,
                                           uint8_t minute,
                                           uint8_t second)
{
  if ((year < 2000U) || (year > 2099U))
  {
    return 0U;
  }

  if ((month == 0U) || (month > 12U) || (day == 0U) || (day > 31U))
  {
    return 0U;
  }

  if ((hour > 23U) || (minute > 59U) || (second > 59U))
  {
    return 0U;
  }

  return 1U;
}
