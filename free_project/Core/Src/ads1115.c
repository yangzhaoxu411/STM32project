/* Includes ------------------------------------------------------------------*/
#include "ads1115.h"

#define ADS1115_REG_CONVERSION        0x00U
#define ADS1115_REG_CONFIG            0x01U
#define ADS1115_REG_LO_THRESH         0x02U
#define ADS1115_REG_HI_THRESH         0x03U

#define ADS1115_OS_SINGLE             0x8000U
#define ADS1115_MUX_SINGLE_0          0x4000U
#define ADS1115_MUX_SINGLE_1          0x5000U
#define ADS1115_MUX_SINGLE_2          0x6000U
#define ADS1115_MUX_SINGLE_3          0x7000U
#define ADS1115_PGA_4_096V            0x0200U
#define ADS1115_MODE_SINGLE           0x0100U
#define ADS1115_DR_860SPS             0x00E0U
#define ADS1115_COMP_POL_ACTIVE_LOW   0x0000U
#define ADS1115_COMP_LAT_NONLATCH     0x0000U
#define ADS1115_COMP_QUE_1CONV        0x0000U

#define ADS1115_RDY_LO_THRESH         0x0000U
#define ADS1115_RDY_HI_THRESH         0x8000U

static uint16_t ADS1115_GetMuxBits(ADS1115_Channel_t channel)
{
  switch (channel)
  {
    case ADS1115_CHANNEL_0:
      return ADS1115_MUX_SINGLE_0;
    case ADS1115_CHANNEL_1:
      return ADS1115_MUX_SINGLE_1;
    case ADS1115_CHANNEL_2:
      return ADS1115_MUX_SINGLE_2;
    case ADS1115_CHANNEL_3:
      return ADS1115_MUX_SINGLE_3;
    default:
      return ADS1115_MUX_SINGLE_0;
  }
}

static HAL_StatusTypeDef ADS1115_WriteRegister(ADS1115_Handle_t *device, uint8_t register_address, uint16_t register_value)
{
  uint8_t payload[2];

  payload[0] = (uint8_t)(register_value >> 8);
  payload[1] = (uint8_t)(register_value & 0xFFU);

  return HAL_I2C_Mem_Write(device->hi2c,
                           (uint16_t)(device->address << 1U),
                           register_address,
                           I2C_MEMADD_SIZE_8BIT,
                           payload,
                           sizeof(payload),
                           ADS1115_I2C_TIMEOUT_MS);
}

static HAL_StatusTypeDef ADS1115_ReadRegisterWithTimeout(ADS1115_Handle_t *device,
                                                         uint8_t register_address,
                                                         uint16_t *register_value,
                                                         uint32_t i2c_timeout_ms)
{
  HAL_StatusTypeDef status;
  uint8_t payload[2];

  if ((device == NULL) || (register_value == NULL))
  {
    return HAL_ERROR;
  }

  if (i2c_timeout_ms == 0U)
  {
    i2c_timeout_ms = 1U;
  }

  status = HAL_I2C_Mem_Read(device->hi2c,
                            (uint16_t)(device->address << 1U),
                            register_address,
                            I2C_MEMADD_SIZE_8BIT,
                            payload,
                            sizeof(payload),
                            i2c_timeout_ms);
  if (status != HAL_OK)
  {
    return status;
  }

  *register_value = (uint16_t)(((uint16_t)payload[0] << 8U) | payload[1]);
  return HAL_OK;
}

HAL_StatusTypeDef ADS1115_Init(ADS1115_Handle_t *device, I2C_HandleTypeDef *hi2c, uint8_t address)
{
  HAL_StatusTypeDef status;

  if ((device == NULL) || (hi2c == NULL))
  {
    return HAL_ERROR;
  }

  device->hi2c = hi2c;
  device->address = address;
  device->full_scale_voltage = 4.096f;
  device->config_base = ADS1115_PGA_4_096V |
                        ADS1115_MODE_SINGLE |
                        ADS1115_DR_860SPS |
                        ADS1115_COMP_POL_ACTIVE_LOW |
                        ADS1115_COMP_LAT_NONLATCH |
                        ADS1115_COMP_QUE_1CONV;

  status = ADS1115_WriteRegister(device, ADS1115_REG_LO_THRESH, ADS1115_RDY_LO_THRESH);
  if (status != HAL_OK)
  {
    return status;
  }

  return ADS1115_WriteRegister(device, ADS1115_REG_HI_THRESH, ADS1115_RDY_HI_THRESH);
}

HAL_StatusTypeDef ADS1115_StartSingleEnded(ADS1115_Handle_t *device, ADS1115_Channel_t channel)
{
  if (device == NULL)
  {
    return HAL_ERROR;
  }

  return ADS1115_WriteRegister(device,
                               ADS1115_REG_CONFIG,
                               ADS1115_OS_SINGLE | ADS1115_GetMuxBits(channel) | device->config_base);
}

HAL_StatusTypeDef ADS1115_WaitConversionReady(ADS1115_Handle_t *device, uint32_t timeout_ms)
{
  HAL_StatusTypeDef status;
  uint16_t config_register;
  uint32_t elapsed_ms;
  uint32_t remaining_timeout_ms;
  uint32_t start_tick;

  if (device == NULL)
  {
    return HAL_ERROR;
  }

  start_tick = HAL_GetTick();
  do
  {
    elapsed_ms = HAL_GetTick() - start_tick;
    if (elapsed_ms >= timeout_ms)
    {
      return HAL_TIMEOUT;
    }

    remaining_timeout_ms = timeout_ms - elapsed_ms;
    status = ADS1115_ReadRegisterWithTimeout(device,
                                             ADS1115_REG_CONFIG,
                                             &config_register,
                                             remaining_timeout_ms);
    if (status != HAL_OK)
    {
      return status;
    }

    if ((config_register & ADS1115_OS_SINGLE) != 0U)
    {
      return HAL_OK;
    }
  } while ((HAL_GetTick() - start_tick) < timeout_ms);

  return HAL_TIMEOUT;
}

HAL_StatusTypeDef ADS1115_ReadRaw(ADS1115_Handle_t *device, int16_t *raw_value)
{
  HAL_StatusTypeDef status;
  uint8_t payload[2];

  if ((device == NULL) || (raw_value == NULL))
  {
    return HAL_ERROR;
  }

  status = HAL_I2C_Mem_Read(device->hi2c,
                            (uint16_t)(device->address << 1U),
                            ADS1115_REG_CONVERSION,
                            I2C_MEMADD_SIZE_8BIT,
                            payload,
                            sizeof(payload),
                            ADS1115_I2C_TIMEOUT_MS);
  if (status != HAL_OK)
  {
    return status;
  }

  *raw_value = (int16_t)(((uint16_t)payload[0] << 8U) | payload[1]);

  return HAL_OK;
}

float ADS1115_RawToVoltage(const ADS1115_Handle_t *device, int16_t raw_value)
{
  if (device == NULL)
  {
    return 0.0f;
  }

  return ((float)raw_value * device->full_scale_voltage) / 32768.0f;
}
