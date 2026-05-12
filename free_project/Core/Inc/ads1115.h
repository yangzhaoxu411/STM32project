/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    ads1115.h
  * @brief   Minimal ADS1115 driver for single-shot sampling with ALERT/RDY.
  ******************************************************************************
  */
/* USER CODE END Header */
#ifndef __ADS1115_H__
#define __ADS1115_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "i2c.h"

#define ADS1115_ADDRESS_GND           0x48U
#define ADS1115_I2C_TIMEOUT_MS        10U

typedef enum
{
  ADS1115_CHANNEL_0 = 0U,
  ADS1115_CHANNEL_1 = 1U,
  ADS1115_CHANNEL_2 = 2U,
  ADS1115_CHANNEL_3 = 3U
} ADS1115_Channel_t;

typedef struct
{
  I2C_HandleTypeDef *hi2c;
  uint8_t address;
  uint16_t config_base;
  float full_scale_voltage;
} ADS1115_Handle_t;

HAL_StatusTypeDef ADS1115_Init(ADS1115_Handle_t *device, I2C_HandleTypeDef *hi2c, uint8_t address);
HAL_StatusTypeDef ADS1115_StartSingleEnded(ADS1115_Handle_t *device, ADS1115_Channel_t channel);
HAL_StatusTypeDef ADS1115_WaitConversionReady(ADS1115_Handle_t *device, uint32_t timeout_ms);
HAL_StatusTypeDef ADS1115_ReadRaw(ADS1115_Handle_t *device, int16_t *raw_value);
float ADS1115_RawToVoltage(const ADS1115_Handle_t *device, int16_t raw_value);

#ifdef __cplusplus
}
#endif

#endif /* __ADS1115_H__ */
