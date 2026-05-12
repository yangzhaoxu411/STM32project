#ifndef __MYIIC_H__
#define __MYIIC_H__

#ifdef __cplusplus
extern "C" {
#endif

#ifndef MYIIC_HAL_INCLUDE
#define MYIIC_HAL_INCLUDE <main.h>
#endif

#include MYIIC_HAL_INCLUDE

#include <stdint.h>

#ifndef MYIIC_DEFAULT_DELAY_US
#define MYIIC_DEFAULT_DELAY_US 5U
#endif

#ifndef MYIIC_DEFAULT_TIMEOUT
#define MYIIC_DEFAULT_TIMEOUT 10U
#endif

#ifndef MYIIC_PRINTF_BUFFER_SIZE
#define MYIIC_PRINTF_BUFFER_SIZE 64U
#endif

/* Notes:
 * 1. main.h is included by default. If your project does not use it, define:
 *    #define MYIIC_HAL_INCLUDE "stm32f1xx_hal.h"
 * 2. External pull-up resistors are recommended for software IIC.
 * 3. Enable the related GPIO clocks before calling MyIIC_Init().
 * 4. deviceAddress7Bit always uses the 7-bit slave address, for example 0x3C.
 * 5. When the peer also uses MyIIC slave mode, set the master's DelayUs to 20us or above.
 */

typedef enum
{
    MYIIC_MEMADDR_8BIT = 1U,
    MYIIC_MEMADDR_16BIT = 2U
} MyIIC_MemAddrSizeTypeDef;

typedef enum
{
    MYIIC_DIRECTION_WRITE = 0U,
    MYIIC_DIRECTION_READ = 1U
} MyIIC_DirectionTypeDef;

typedef struct
{
    GPIO_TypeDef *SCL_Port;
    uint16_t SCL_Pin;
    GPIO_TypeDef *SDA_Port;
    uint16_t SDA_Pin;
    uint16_t DelayUs;
    uint32_t Timeout;
} MyIIC_HandleTypeDef;

#define MYIIC_HANDLE_DEFAULT(scl_port, scl_pin, sda_port, sda_pin) \
    {                                                               \
        (scl_port),                                                 \
        (scl_pin),                                                  \
        (sda_port),                                                 \
        (sda_pin),                                                  \
        MYIIC_DEFAULT_DELAY_US,                                     \
        MYIIC_DEFAULT_TIMEOUT                                       \
    }

HAL_StatusTypeDef MyIIC_Init(MyIIC_HandleTypeDef *hiic);
void MyIIC_SetPins(MyIIC_HandleTypeDef *hiic,
                   GPIO_TypeDef *sclPort,
                   uint16_t sclPin,
                   GPIO_TypeDef *sdaPort,
                   uint16_t sdaPin);
void MyIIC_SetSpeed(MyIIC_HandleTypeDef *hiic, uint16_t delayUs);
void MyIIC_SetTimeout(MyIIC_HandleTypeDef *hiic, uint32_t timeoutMs);
HAL_StatusTypeDef MyIIC_BusRecover(MyIIC_HandleTypeDef *hiic);

HAL_StatusTypeDef MyIIC_MasterTransmit(MyIIC_HandleTypeDef *hiic,
                                       uint16_t deviceAddress7Bit,
                                       const uint8_t *pData,
                                       uint16_t size);
HAL_StatusTypeDef MyIIC_MasterReceive(MyIIC_HandleTypeDef *hiic,
                                      uint16_t deviceAddress7Bit,
                                      uint8_t *pData,
                                      uint16_t size);
HAL_StatusTypeDef MyIIC_MemWrite(MyIIC_HandleTypeDef *hiic,
                                 uint16_t deviceAddress7Bit,
                                 uint16_t memAddress,
                                 MyIIC_MemAddrSizeTypeDef memAddrSize,
                                 const uint8_t *pData,
                                 uint16_t size);
HAL_StatusTypeDef MyIIC_MemRead(MyIIC_HandleTypeDef *hiic,
                                uint16_t deviceAddress7Bit,
                                uint16_t memAddress,
                                MyIIC_MemAddrSizeTypeDef memAddrSize,
                                uint8_t *pData,
                                uint16_t size);

HAL_StatusTypeDef MyIIC_MasterTransmitString(MyIIC_HandleTypeDef *hiic,
                                             uint16_t deviceAddress7Bit,
                                             const char *string);
HAL_StatusTypeDef MyIIC_MemWriteString(MyIIC_HandleTypeDef *hiic,
                                       uint16_t deviceAddress7Bit,
                                       uint16_t memAddress,
                                       MyIIC_MemAddrSizeTypeDef memAddrSize,
                                       const char *string);
HAL_StatusTypeDef MyIIC_MasterTransmitValue(MyIIC_HandleTypeDef *hiic,
                                            uint16_t deviceAddress7Bit,
                                            const void *pValue,
                                            uint16_t size);
HAL_StatusTypeDef MyIIC_MemWriteValue(MyIIC_HandleTypeDef *hiic,
                                      uint16_t deviceAddress7Bit,
                                      uint16_t memAddress,
                                      MyIIC_MemAddrSizeTypeDef memAddrSize,
                                      const void *pValue,
                                      uint16_t size);
HAL_StatusTypeDef MyIIC_MasterPrintf(MyIIC_HandleTypeDef *hiic,
                                     uint16_t deviceAddress7Bit,
                                     const char *format,
                                     ...);
HAL_StatusTypeDef MyIIC_MemPrintf(MyIIC_HandleTypeDef *hiic,
                                  uint16_t deviceAddress7Bit,
                                  uint16_t memAddress,
                                  MyIIC_MemAddrSizeTypeDef memAddrSize,
                                  const char *format,
                                  ...);

HAL_StatusTypeDef MyIIC_SlaveWaitAddress(MyIIC_HandleTypeDef *hiic,
                                         uint16_t ownAddress7Bit,
                                         MyIIC_DirectionTypeDef *pDirection,
                                         uint32_t timeoutMs);
HAL_StatusTypeDef MyIIC_SlaveReceive(MyIIC_HandleTypeDef *hiic,
                                     uint8_t *pData,
                                     uint16_t size);
HAL_StatusTypeDef MyIIC_SlaveTransmit(MyIIC_HandleTypeDef *hiic,
                                      const uint8_t *pData,
                                      uint16_t size);
HAL_StatusTypeDef MyIIC_SlaveWaitStop(MyIIC_HandleTypeDef *hiic,
                                      uint32_t timeoutMs);
HAL_StatusTypeDef MyIIC_SlaveReceiveFrame(MyIIC_HandleTypeDef *hiic,
                                          uint16_t ownAddress7Bit,
                                          uint8_t *pData,
                                          uint16_t size,
                                          uint32_t timeoutMs);
HAL_StatusTypeDef MyIIC_SlaveTransmitFrame(MyIIC_HandleTypeDef *hiic,
                                           uint16_t ownAddress7Bit,
                                           const uint8_t *pData,
                                           uint16_t size,
                                           uint32_t timeoutMs);

#ifdef __cplusplus
}
#endif

#endif
