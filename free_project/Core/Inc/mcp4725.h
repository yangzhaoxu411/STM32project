/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    mcp4725.h
  * @brief   Minimal MCP4725 DAC driver.
  ******************************************************************************
  */
/* USER CODE END Header */
#ifndef __MCP4725_H__
#define __MCP4725_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "i2c.h"

#define MCP4725_ADDRESS_GND           0x60U
#define MCP4725_ADDRESS_VDD           0x61U
#define MCP4725_I2C_TIMEOUT_MS        10U

typedef struct
{
  I2C_HandleTypeDef *hi2c;
  uint8_t address;
  float vdd_voltage;
} MCP4725_Handle_t;

HAL_StatusTypeDef MCP4725_Init(MCP4725_Handle_t *device, I2C_HandleTypeDef *hi2c, uint8_t address, float vdd_voltage);
uint16_t MCP4725_VoltageToCode(const MCP4725_Handle_t *device, float voltage);
HAL_StatusTypeDef MCP4725_SetRaw(MCP4725_Handle_t *device, uint16_t code);
HAL_StatusTypeDef MCP4725_SetVoltage(MCP4725_Handle_t *device, float voltage, uint16_t *applied_code);

#ifdef __cplusplus
}
#endif

#endif /* __MCP4725_H__ */
