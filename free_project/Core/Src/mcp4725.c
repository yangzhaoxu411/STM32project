/* Includes ------------------------------------------------------------------*/
#include "mcp4725.h"

#define MCP4725_WRITE_DAC_CMD         0x40U

HAL_StatusTypeDef MCP4725_Init(MCP4725_Handle_t *device, I2C_HandleTypeDef *hi2c, uint8_t address, float vdd_voltage)
{
  if ((device == NULL) || (hi2c == NULL) || (vdd_voltage <= 0.0f))
  {
    return HAL_ERROR;
  }

  device->hi2c = hi2c;
  device->address = address;
  device->vdd_voltage = vdd_voltage;

  return HAL_OK;
}

uint16_t MCP4725_VoltageToCode(const MCP4725_Handle_t *device, float voltage)
{
  float normalized;

  if ((device == NULL) || (device->vdd_voltage <= 0.0f))
  {
    return 0U;
  }

  if (voltage <= 0.0f)
  {
    return 0U;
  }

  if (voltage >= device->vdd_voltage)
  {
    return 4095U;
  }

  normalized = voltage / device->vdd_voltage;

  return (uint16_t)(normalized * 4095.0f + 0.5f);
}

HAL_StatusTypeDef MCP4725_SetRaw(MCP4725_Handle_t *device, uint16_t code)
{
  uint8_t payload[3];

  if (device == NULL)
  {
    return HAL_ERROR;
  }

  if (code > 4095U)
  {
    code = 4095U;
  }

  payload[0] = MCP4725_WRITE_DAC_CMD;
  payload[1] = (uint8_t)(code >> 4U);
  payload[2] = (uint8_t)((code & 0x000FU) << 4U);

  return HAL_I2C_Master_Transmit(device->hi2c,
                                 (uint16_t)(device->address << 1U),
                                 payload,
                                 sizeof(payload),
                                 MCP4725_I2C_TIMEOUT_MS);
}

HAL_StatusTypeDef MCP4725_SetVoltage(MCP4725_Handle_t *device, float voltage, uint16_t *applied_code)
{
  uint16_t code;

  if (device == NULL)
  {
    return HAL_ERROR;
  }

  code = MCP4725_VoltageToCode(device, voltage);

  if (applied_code != NULL)
  {
    *applied_code = code;
  }

  return MCP4725_SetRaw(device, code);
}
