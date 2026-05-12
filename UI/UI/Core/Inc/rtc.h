#ifndef __RTC_H__
#define __RTC_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

extern RTC_HandleTypeDef hrtc;

void MX_RTC_Init(void);
void RTC_Service_InitDefaults(void);
HAL_StatusTypeDef RTC_Service_ApplyDateTime(uint16_t year,
                                           uint8_t month,
                                           uint8_t day,
                                           uint8_t hour,
                                           uint8_t minute,
                                           uint8_t second);
uint8_t RTC_Service_ReadDateTime(uint16_t *year,
                                 uint8_t *month,
                                 uint8_t *day,
                                 uint8_t *hour,
                                 uint8_t *minute,
                                 uint8_t *second);

#ifdef __cplusplus
}
#endif

#endif
