#include "MyIIC.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#if defined(GPIO_SPEED_FREQ_VERY_HIGH)
#define MYIIC_GPIO_SPEED GPIO_SPEED_FREQ_VERY_HIGH
#elif defined(GPIO_SPEED_FREQ_HIGH)
#define MYIIC_GPIO_SPEED GPIO_SPEED_FREQ_HIGH
#elif defined(GPIO_SPEED_FREQ_MEDIUM)
#define MYIIC_GPIO_SPEED GPIO_SPEED_FREQ_MEDIUM
#else
#define MYIIC_GPIO_SPEED GPIO_SPEED_FREQ_LOW
#endif

static uint8_t MyIIC_IsValidHandle(const MyIIC_HandleTypeDef *hiic);
static void MyIIC_DelayInit(void);
static void MyIIC_DelayUs(uint32_t delayUs);
static void MyIIC_SCL_Write(const MyIIC_HandleTypeDef *hiic, GPIO_PinState state);
static void MyIIC_SDA_Write(const MyIIC_HandleTypeDef *hiic, GPIO_PinState state);
static GPIO_PinState MyIIC_SCL_Read(const MyIIC_HandleTypeDef *hiic);
static GPIO_PinState MyIIC_SDA_Read(const MyIIC_HandleTypeDef *hiic);
static HAL_StatusTypeDef MyIIC_WaitPinState(GPIO_TypeDef *GPIOx,
                                            uint16_t GPIO_Pin,
                                            GPIO_PinState pinState,
                                            uint32_t timeoutMs);
static HAL_StatusTypeDef MyIIC_WaitLineHigh(GPIO_TypeDef *GPIOx,
                                            uint16_t GPIO_Pin,
                                            uint32_t timeoutMs);
static HAL_StatusTypeDef MyIIC_Start(MyIIC_HandleTypeDef *hiic);
static HAL_StatusTypeDef MyIIC_Stop(MyIIC_HandleTypeDef *hiic);
static HAL_StatusTypeDef MyIIC_WriteByte(MyIIC_HandleTypeDef *hiic, uint8_t byte);
static HAL_StatusTypeDef MyIIC_ReadByte(MyIIC_HandleTypeDef *hiic, uint8_t *pValue);
static HAL_StatusTypeDef MyIIC_WaitAck(MyIIC_HandleTypeDef *hiic);
static HAL_StatusTypeDef MyIIC_SendAck(MyIIC_HandleTypeDef *hiic);
static HAL_StatusTypeDef MyIIC_SendNack(MyIIC_HandleTypeDef *hiic);
static HAL_StatusTypeDef MyIIC_WriteAddress(MyIIC_HandleTypeDef *hiic,
                                            uint16_t deviceAddress7Bit,
                                            uint8_t read);
static HAL_StatusTypeDef MyIIC_WriteMemAddress(MyIIC_HandleTypeDef *hiic,
                                               uint16_t memAddress,
                                               MyIIC_MemAddrSizeTypeDef memAddrSize);
static HAL_StatusTypeDef MyIIC_SlaveWaitStart(MyIIC_HandleTypeDef *hiic,
                                              uint32_t timeoutMs);
static HAL_StatusTypeDef MyIIC_SlaveReadByteRaw(MyIIC_HandleTypeDef *hiic,
                                                uint8_t *pValue,
                                                uint32_t timeoutMs);
static HAL_StatusTypeDef MyIIC_SlaveSendResponseBit(MyIIC_HandleTypeDef *hiic,
                                                    uint8_t ack,
                                                    uint32_t timeoutMs);
static HAL_StatusTypeDef MyIIC_SlaveReadMasterAck(MyIIC_HandleTypeDef *hiic,
                                                  uint8_t *pIsAck,
                                                  uint32_t timeoutMs);
static HAL_StatusTypeDef MyIIC_SlaveWriteByte(MyIIC_HandleTypeDef *hiic,
                                              uint8_t byte,
                                              uint32_t timeoutMs);
static uint16_t MyIIC_StringLength16(const char *string);
static HAL_StatusTypeDef MyIIC_FormatAndSend(MyIIC_HandleTypeDef *hiic,
                                             uint16_t deviceAddress7Bit,
                                             uint16_t memAddress,
                                             MyIIC_MemAddrSizeTypeDef memAddrSize,
                                             uint8_t useMemAddress,
                                             const char *format,
                                             va_list args);

HAL_StatusTypeDef MyIIC_Init(MyIIC_HandleTypeDef *hiic)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    if (MyIIC_IsValidHandle(hiic) == 0U)
    {
        return HAL_ERROR;
    }

    if (hiic->DelayUs == 0U)
    {
        hiic->DelayUs = MYIIC_DEFAULT_DELAY_US;
    }

    if (hiic->Timeout == 0U)
    {
        hiic->Timeout = MYIIC_DEFAULT_TIMEOUT;
    }

    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_OD;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    GPIO_InitStruct.Speed = MYIIC_GPIO_SPEED;

    GPIO_InitStruct.Pin = hiic->SCL_Pin;
    HAL_GPIO_Init(hiic->SCL_Port, &GPIO_InitStruct);

    GPIO_InitStruct.Pin = hiic->SDA_Pin;
    HAL_GPIO_Init(hiic->SDA_Port, &GPIO_InitStruct);

    MyIIC_SCL_Write(hiic, GPIO_PIN_SET);
    MyIIC_SDA_Write(hiic, GPIO_PIN_SET);
    MyIIC_DelayInit();

    return HAL_OK;
}

void MyIIC_SetPins(MyIIC_HandleTypeDef *hiic,
                   GPIO_TypeDef *sclPort,
                   uint16_t sclPin,
                   GPIO_TypeDef *sdaPort,
                   uint16_t sdaPin)
{
    if (hiic == NULL)
    {
        return;
    }

    hiic->SCL_Port = sclPort;
    hiic->SCL_Pin = sclPin;
    hiic->SDA_Port = sdaPort;
    hiic->SDA_Pin = sdaPin;
}

void MyIIC_SetSpeed(MyIIC_HandleTypeDef *hiic, uint16_t delayUs)
{
    if ((hiic == NULL) || (delayUs == 0U))
    {
        return;
    }

    hiic->DelayUs = delayUs;
}

void MyIIC_SetTimeout(MyIIC_HandleTypeDef *hiic, uint32_t timeoutMs)
{
    if ((hiic == NULL) || (timeoutMs == 0U))
    {
        return;
    }

    hiic->Timeout = timeoutMs;
}

HAL_StatusTypeDef MyIIC_BusRecover(MyIIC_HandleTypeDef *hiic)
{
    uint8_t pulse;
    HAL_StatusTypeDef status;

    if (MyIIC_IsValidHandle(hiic) == 0U)
    {
        return HAL_ERROR;
    }

    MyIIC_SDA_Write(hiic, GPIO_PIN_SET);

    for (pulse = 0U; pulse < 9U; pulse++)
    {
        MyIIC_SCL_Write(hiic, GPIO_PIN_SET);
        status = MyIIC_WaitLineHigh(hiic->SCL_Port, hiic->SCL_Pin, hiic->Timeout);
        if (status != HAL_OK)
        {
            return status;
        }

        MyIIC_DelayUs(hiic->DelayUs);
        MyIIC_SCL_Write(hiic, GPIO_PIN_RESET);
        MyIIC_DelayUs(hiic->DelayUs);
    }

    MyIIC_SDA_Write(hiic, GPIO_PIN_RESET);
    MyIIC_DelayUs(hiic->DelayUs);
    MyIIC_SCL_Write(hiic, GPIO_PIN_SET);
    status = MyIIC_WaitLineHigh(hiic->SCL_Port, hiic->SCL_Pin, hiic->Timeout);
    if (status != HAL_OK)
    {
        return status;
    }

    MyIIC_DelayUs(hiic->DelayUs);
    MyIIC_SDA_Write(hiic, GPIO_PIN_SET);
    MyIIC_DelayUs(hiic->DelayUs);

    return HAL_OK;
}

HAL_StatusTypeDef MyIIC_MasterTransmit(MyIIC_HandleTypeDef *hiic,
                                       uint16_t deviceAddress7Bit,
                                       const uint8_t *pData,
                                       uint16_t size)
{
    uint16_t index;
    HAL_StatusTypeDef status;

    if ((MyIIC_IsValidHandle(hiic) == 0U) || ((pData == NULL) && (size > 0U)))
    {
        return HAL_ERROR;
    }

    status = MyIIC_Start(hiic);
    if (status != HAL_OK)
    {
        return status;
    }

    status = MyIIC_WriteAddress(hiic, deviceAddress7Bit, 0U);
    if (status != HAL_OK)
    {
        (void)MyIIC_Stop(hiic);
        return status;
    }

    for (index = 0U; index < size; index++)
    {
        status = MyIIC_WriteByte(hiic, pData[index]);
        if (status != HAL_OK)
        {
            (void)MyIIC_Stop(hiic);
            return status;
        }
    }

    return MyIIC_Stop(hiic);
}

HAL_StatusTypeDef MyIIC_MasterReceive(MyIIC_HandleTypeDef *hiic,
                                      uint16_t deviceAddress7Bit,
                                      uint8_t *pData,
                                      uint16_t size)
{
    uint16_t index;
    HAL_StatusTypeDef status;

    if ((MyIIC_IsValidHandle(hiic) == 0U) || ((pData == NULL) && (size > 0U)))
    {
        return HAL_ERROR;
    }

    status = MyIIC_Start(hiic);
    if (status != HAL_OK)
    {
        return status;
    }

    status = MyIIC_WriteAddress(hiic, deviceAddress7Bit, 1U);
    if (status != HAL_OK)
    {
        (void)MyIIC_Stop(hiic);
        return status;
    }

    for (index = 0U; index < size; index++)
    {
        status = MyIIC_ReadByte(hiic, &pData[index]);
        if (status != HAL_OK)
        {
            (void)MyIIC_Stop(hiic);
            return status;
        }

        if (index < (uint16_t)(size - 1U))
        {
            status = MyIIC_SendAck(hiic);
        }
        else
        {
            status = MyIIC_SendNack(hiic);
        }

        if (status != HAL_OK)
        {
            (void)MyIIC_Stop(hiic);
            return status;
        }
    }

    return MyIIC_Stop(hiic);
}

HAL_StatusTypeDef MyIIC_MemWrite(MyIIC_HandleTypeDef *hiic,
                                 uint16_t deviceAddress7Bit,
                                 uint16_t memAddress,
                                 MyIIC_MemAddrSizeTypeDef memAddrSize,
                                 const uint8_t *pData,
                                 uint16_t size)
{
    uint16_t index;
    HAL_StatusTypeDef status;

    if ((MyIIC_IsValidHandle(hiic) == 0U) || ((pData == NULL) && (size > 0U)))
    {
        return HAL_ERROR;
    }

    status = MyIIC_Start(hiic);
    if (status != HAL_OK)
    {
        return status;
    }

    status = MyIIC_WriteAddress(hiic, deviceAddress7Bit, 0U);
    if (status != HAL_OK)
    {
        (void)MyIIC_Stop(hiic);
        return status;
    }

    status = MyIIC_WriteMemAddress(hiic, memAddress, memAddrSize);
    if (status != HAL_OK)
    {
        (void)MyIIC_Stop(hiic);
        return status;
    }

    for (index = 0U; index < size; index++)
    {
        status = MyIIC_WriteByte(hiic, pData[index]);
        if (status != HAL_OK)
        {
            (void)MyIIC_Stop(hiic);
            return status;
        }
    }

    return MyIIC_Stop(hiic);
}

HAL_StatusTypeDef MyIIC_MemRead(MyIIC_HandleTypeDef *hiic,
                                uint16_t deviceAddress7Bit,
                                uint16_t memAddress,
                                MyIIC_MemAddrSizeTypeDef memAddrSize,
                                uint8_t *pData,
                                uint16_t size)
{
    uint16_t index;
    HAL_StatusTypeDef status;

    if ((MyIIC_IsValidHandle(hiic) == 0U) || ((pData == NULL) && (size > 0U)))
    {
        return HAL_ERROR;
    }

    status = MyIIC_Start(hiic);
    if (status != HAL_OK)
    {
        return status;
    }

    status = MyIIC_WriteAddress(hiic, deviceAddress7Bit, 0U);
    if (status != HAL_OK)
    {
        (void)MyIIC_Stop(hiic);
        return status;
    }

    status = MyIIC_WriteMemAddress(hiic, memAddress, memAddrSize);
    if (status != HAL_OK)
    {
        (void)MyIIC_Stop(hiic);
        return status;
    }

    status = MyIIC_Start(hiic);
    if (status != HAL_OK)
    {
        (void)MyIIC_Stop(hiic);
        return status;
    }

    status = MyIIC_WriteAddress(hiic, deviceAddress7Bit, 1U);
    if (status != HAL_OK)
    {
        (void)MyIIC_Stop(hiic);
        return status;
    }

    for (index = 0U; index < size; index++)
    {
        status = MyIIC_ReadByte(hiic, &pData[index]);
        if (status != HAL_OK)
        {
            (void)MyIIC_Stop(hiic);
            return status;
        }

        if (index < (uint16_t)(size - 1U))
        {
            status = MyIIC_SendAck(hiic);
        }
        else
        {
            status = MyIIC_SendNack(hiic);
        }

        if (status != HAL_OK)
        {
            (void)MyIIC_Stop(hiic);
            return status;
        }
    }

    return MyIIC_Stop(hiic);
}

HAL_StatusTypeDef MyIIC_MasterTransmitString(MyIIC_HandleTypeDef *hiic,
                                             uint16_t deviceAddress7Bit,
                                             const char *string)
{
    uint16_t size;

    if (string == NULL)
    {
        return HAL_ERROR;
    }

    size = MyIIC_StringLength16(string);

    return MyIIC_MasterTransmit(hiic, deviceAddress7Bit, (const uint8_t *)string, size);
}

HAL_StatusTypeDef MyIIC_MemWriteString(MyIIC_HandleTypeDef *hiic,
                                       uint16_t deviceAddress7Bit,
                                       uint16_t memAddress,
                                       MyIIC_MemAddrSizeTypeDef memAddrSize,
                                       const char *string)
{
    uint16_t size;

    if (string == NULL)
    {
        return HAL_ERROR;
    }

    size = MyIIC_StringLength16(string);

    return MyIIC_MemWrite(hiic,
                          deviceAddress7Bit,
                          memAddress,
                          memAddrSize,
                          (const uint8_t *)string,
                          size);
}

HAL_StatusTypeDef MyIIC_MasterTransmitValue(MyIIC_HandleTypeDef *hiic,
                                            uint16_t deviceAddress7Bit,
                                            const void *pValue,
                                            uint16_t size)
{
    return MyIIC_MasterTransmit(hiic, deviceAddress7Bit, (const uint8_t *)pValue, size);
}

HAL_StatusTypeDef MyIIC_MemWriteValue(MyIIC_HandleTypeDef *hiic,
                                      uint16_t deviceAddress7Bit,
                                      uint16_t memAddress,
                                      MyIIC_MemAddrSizeTypeDef memAddrSize,
                                      const void *pValue,
                                      uint16_t size)
{
    return MyIIC_MemWrite(hiic,
                          deviceAddress7Bit,
                          memAddress,
                          memAddrSize,
                          (const uint8_t *)pValue,
                          size);
}

HAL_StatusTypeDef MyIIC_MasterPrintf(MyIIC_HandleTypeDef *hiic,
                                     uint16_t deviceAddress7Bit,
                                     const char *format,
                                     ...)
{
    HAL_StatusTypeDef status;
    va_list args;

    va_start(args, format);
    status = MyIIC_FormatAndSend(hiic,
                                 deviceAddress7Bit,
                                 0U,
                                 MYIIC_MEMADDR_8BIT,
                                 0U,
                                 format,
                                 args);
    va_end(args);

    return status;
}

HAL_StatusTypeDef MyIIC_MemPrintf(MyIIC_HandleTypeDef *hiic,
                                  uint16_t deviceAddress7Bit,
                                  uint16_t memAddress,
                                  MyIIC_MemAddrSizeTypeDef memAddrSize,
                                  const char *format,
                                  ...)
{
    HAL_StatusTypeDef status;
    va_list args;

    va_start(args, format);
    status = MyIIC_FormatAndSend(hiic,
                                 deviceAddress7Bit,
                                 memAddress,
                                 memAddrSize,
                                 1U,
                                 format,
                                 args);
    va_end(args);

    return status;
}

HAL_StatusTypeDef MyIIC_SlaveWaitAddress(MyIIC_HandleTypeDef *hiic,
                                         uint16_t ownAddress7Bit,
                                         MyIIC_DirectionTypeDef *pDirection,
                                         uint32_t timeoutMs)
{
    uint32_t tickStart;
    uint32_t waitTime;
    uint32_t elapsed;
    HAL_StatusTypeDef status;
    uint8_t addressByte;

    if ((MyIIC_IsValidHandle(hiic) == 0U) || (pDirection == NULL) || (ownAddress7Bit > 0x7FU))
    {
        return HAL_ERROR;
    }

    MyIIC_SDA_Write(hiic, GPIO_PIN_SET);
    MyIIC_SCL_Write(hiic, GPIO_PIN_SET);

    tickStart = HAL_GetTick();

    while (1)
    {
        waitTime = timeoutMs;

        if (timeoutMs != HAL_MAX_DELAY)
        {
            elapsed = HAL_GetTick() - tickStart;
            if (elapsed >= timeoutMs)
            {
                return HAL_TIMEOUT;
            }

            waitTime = timeoutMs - elapsed;
        }

        status = MyIIC_SlaveWaitStart(hiic, waitTime);
        if (status != HAL_OK)
        {
            return status;
        }

        status = MyIIC_SlaveReadByteRaw(hiic, &addressByte, hiic->Timeout);
        if (status != HAL_OK)
        {
            return status;
        }

        if ((uint8_t)(addressByte >> 1) == (uint8_t)ownAddress7Bit)
        {
            status = MyIIC_SlaveSendResponseBit(hiic, 1U, hiic->Timeout);
            if (status != HAL_OK)
            {
                return status;
            }

            *pDirection = ((addressByte & 0x01U) == 0U) ? MYIIC_DIRECTION_WRITE : MYIIC_DIRECTION_READ;

            return HAL_OK;
        }

        status = MyIIC_SlaveSendResponseBit(hiic, 0U, hiic->Timeout);
        if (status != HAL_OK)
        {
            return status;
        }

        (void)MyIIC_SlaveWaitStop(hiic, hiic->Timeout);
    }
}

HAL_StatusTypeDef MyIIC_SlaveReceive(MyIIC_HandleTypeDef *hiic,
                                     uint8_t *pData,
                                     uint16_t size)
{
    uint16_t index;
    HAL_StatusTypeDef status;

    if ((MyIIC_IsValidHandle(hiic) == 0U) || ((pData == NULL) && (size > 0U)))
    {
        return HAL_ERROR;
    }

    for (index = 0U; index < size; index++)
    {
        status = MyIIC_SlaveReadByteRaw(hiic, &pData[index], hiic->Timeout);
        if (status != HAL_OK)
        {
            return status;
        }

        status = MyIIC_SlaveSendResponseBit(hiic, 1U, hiic->Timeout);
        if (status != HAL_OK)
        {
            return status;
        }
    }

    return HAL_OK;
}

HAL_StatusTypeDef MyIIC_SlaveTransmit(MyIIC_HandleTypeDef *hiic,
                                      const uint8_t *pData,
                                      uint16_t size)
{
    uint16_t index;
    HAL_StatusTypeDef status;
    uint8_t isAck;

    if ((MyIIC_IsValidHandle(hiic) == 0U) || ((pData == NULL) && (size > 0U)))
    {
        return HAL_ERROR;
    }

    for (index = 0U; index < size; index++)
    {
        status = MyIIC_SlaveWriteByte(hiic, pData[index], hiic->Timeout);
        if (status != HAL_OK)
        {
            return status;
        }

        status = MyIIC_SlaveReadMasterAck(hiic, &isAck, hiic->Timeout);
        if (status != HAL_OK)
        {
            return status;
        }

        if ((index < (uint16_t)(size - 1U)) && (isAck == 0U))
        {
            return HAL_ERROR;
        }

        if ((index == (uint16_t)(size - 1U)) && (isAck != 0U))
        {
            return HAL_ERROR;
        }
    }

    return HAL_OK;
}

HAL_StatusTypeDef MyIIC_SlaveWaitStop(MyIIC_HandleTypeDef *hiic,
                                      uint32_t timeoutMs)
{
    uint32_t tickStart;
    GPIO_PinState previousSda;
    GPIO_PinState sclState;
    GPIO_PinState sdaState;

    if (MyIIC_IsValidHandle(hiic) == 0U)
    {
        return HAL_ERROR;
    }

    tickStart = HAL_GetTick();
    previousSda = MyIIC_SDA_Read(hiic);

    while (1)
    {
        sclState = MyIIC_SCL_Read(hiic);
        sdaState = MyIIC_SDA_Read(hiic);

        if ((sclState == GPIO_PIN_SET) && (sdaState == GPIO_PIN_SET))
        {
            return HAL_OK;
        }

        if ((sclState == GPIO_PIN_SET) && (previousSda == GPIO_PIN_RESET) && (sdaState == GPIO_PIN_SET))
        {
            return HAL_OK;
        }

        previousSda = sdaState;

        if ((timeoutMs != HAL_MAX_DELAY) && ((HAL_GetTick() - tickStart) >= timeoutMs))
        {
            return HAL_TIMEOUT;
        }
    }
}

HAL_StatusTypeDef MyIIC_SlaveReceiveFrame(MyIIC_HandleTypeDef *hiic,
                                          uint16_t ownAddress7Bit,
                                          uint8_t *pData,
                                          uint16_t size,
                                          uint32_t timeoutMs)
{
    MyIIC_DirectionTypeDef direction;
    HAL_StatusTypeDef status;

    status = MyIIC_SlaveWaitAddress(hiic, ownAddress7Bit, &direction, timeoutMs);
    if (status != HAL_OK)
    {
        return status;
    }

    if (direction != MYIIC_DIRECTION_WRITE)
    {
        (void)MyIIC_SlaveWaitStop(hiic, hiic->Timeout);
        return HAL_ERROR;
    }

    status = MyIIC_SlaveReceive(hiic, pData, size);
    if (status != HAL_OK)
    {
        return status;
    }

    return MyIIC_SlaveWaitStop(hiic, hiic->Timeout);
}

HAL_StatusTypeDef MyIIC_SlaveTransmitFrame(MyIIC_HandleTypeDef *hiic,
                                           uint16_t ownAddress7Bit,
                                           const uint8_t *pData,
                                           uint16_t size,
                                           uint32_t timeoutMs)
{
    MyIIC_DirectionTypeDef direction;
    HAL_StatusTypeDef status;

    status = MyIIC_SlaveWaitAddress(hiic, ownAddress7Bit, &direction, timeoutMs);
    if (status != HAL_OK)
    {
        return status;
    }

    if (direction != MYIIC_DIRECTION_READ)
    {
        (void)MyIIC_SlaveWaitStop(hiic, hiic->Timeout);
        return HAL_ERROR;
    }

    status = MyIIC_SlaveTransmit(hiic, pData, size);
    if (status != HAL_OK)
    {
        return status;
    }

    return MyIIC_SlaveWaitStop(hiic, hiic->Timeout);
}

static uint8_t MyIIC_IsValidHandle(const MyIIC_HandleTypeDef *hiic)
{
    if ((hiic == NULL) ||
        (hiic->SCL_Port == NULL) ||
        (hiic->SDA_Port == NULL) ||
        (hiic->SCL_Pin == 0U) ||
        (hiic->SDA_Pin == 0U))
    {
        return 0U;
    }

    return 1U;
}

static void MyIIC_DelayInit(void)
{
#if defined(DWT) && defined(CoreDebug) && defined(DWT_CTRL_CYCCNTENA_Msk) && \
    defined(CoreDebug_DEMCR_TRCENA_Msk)
    static uint8_t dwtReady = 0U;

    if (dwtReady == 0U)
    {
        CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
        DWT->CYCCNT = 0U;
        DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
        dwtReady = 1U;
    }
#endif
}

static void MyIIC_DelayUs(uint32_t delayUs)
{
#if defined(DWT) && defined(DWT_CTRL_CYCCNTENA_Msk)
    uint32_t startTicks;
    uint32_t waitTicks;
#endif
    volatile uint32_t loops;

    if (delayUs == 0U)
    {
        return;
    }

#if defined(DWT) && defined(DWT_CTRL_CYCCNTENA_Msk)
    if ((DWT->CTRL & DWT_CTRL_CYCCNTENA_Msk) != 0U)
    {
        waitTicks = delayUs * (SystemCoreClock / 1000000U);
        if (waitTicks == 0U)
        {
            waitTicks = 1U;
        }

        startTicks = DWT->CYCCNT;
        while ((uint32_t)(DWT->CYCCNT - startTicks) < waitTicks)
        {
        }

        return;
    }
#endif

    loops = (SystemCoreClock / 4000000U) * delayUs;
    if (loops == 0U)
    {
        loops = delayUs;
    }

    while (loops > 0U)
    {
        loops--;
        __NOP();
    }
}

static void MyIIC_SCL_Write(const MyIIC_HandleTypeDef *hiic, GPIO_PinState state)
{
    HAL_GPIO_WritePin(hiic->SCL_Port, hiic->SCL_Pin, state);
}

static void MyIIC_SDA_Write(const MyIIC_HandleTypeDef *hiic, GPIO_PinState state)
{
    HAL_GPIO_WritePin(hiic->SDA_Port, hiic->SDA_Pin, state);
}

static GPIO_PinState MyIIC_SCL_Read(const MyIIC_HandleTypeDef *hiic)
{
    return HAL_GPIO_ReadPin(hiic->SCL_Port, hiic->SCL_Pin);
}

static GPIO_PinState MyIIC_SDA_Read(const MyIIC_HandleTypeDef *hiic)
{
    return HAL_GPIO_ReadPin(hiic->SDA_Port, hiic->SDA_Pin);
}

static HAL_StatusTypeDef MyIIC_WaitPinState(GPIO_TypeDef *GPIOx,
                                            uint16_t GPIO_Pin,
                                            GPIO_PinState pinState,
                                            uint32_t timeoutMs)
{
    uint32_t tickStart = HAL_GetTick();

    while (HAL_GPIO_ReadPin(GPIOx, GPIO_Pin) != pinState)
    {
        if ((timeoutMs != HAL_MAX_DELAY) && ((HAL_GetTick() - tickStart) >= timeoutMs))
        {
            return HAL_TIMEOUT;
        }
    }

    return HAL_OK;
}

static HAL_StatusTypeDef MyIIC_WaitLineHigh(GPIO_TypeDef *GPIOx,
                                            uint16_t GPIO_Pin,
                                            uint32_t timeoutMs)
{
    return MyIIC_WaitPinState(GPIOx, GPIO_Pin, GPIO_PIN_SET, timeoutMs);
}

static HAL_StatusTypeDef MyIIC_Start(MyIIC_HandleTypeDef *hiic)
{
    HAL_StatusTypeDef status;

    MyIIC_SDA_Write(hiic, GPIO_PIN_SET);
    MyIIC_SCL_Write(hiic, GPIO_PIN_SET);

    status = MyIIC_WaitLineHigh(hiic->SCL_Port, hiic->SCL_Pin, hiic->Timeout);
    if (status != HAL_OK)
    {
        return status;
    }

    MyIIC_DelayUs(hiic->DelayUs);

    if (MyIIC_SDA_Read(hiic) == GPIO_PIN_RESET)
    {
        return HAL_BUSY;
    }

    MyIIC_SDA_Write(hiic, GPIO_PIN_RESET);
    MyIIC_DelayUs(hiic->DelayUs);
    MyIIC_SCL_Write(hiic, GPIO_PIN_RESET);
    MyIIC_DelayUs(hiic->DelayUs);

    return HAL_OK;
}

static HAL_StatusTypeDef MyIIC_Stop(MyIIC_HandleTypeDef *hiic)
{
    HAL_StatusTypeDef status;

    MyIIC_SCL_Write(hiic, GPIO_PIN_RESET);
    MyIIC_SDA_Write(hiic, GPIO_PIN_RESET);
    MyIIC_DelayUs(hiic->DelayUs);

    MyIIC_SCL_Write(hiic, GPIO_PIN_SET);
    status = MyIIC_WaitLineHigh(hiic->SCL_Port, hiic->SCL_Pin, hiic->Timeout);
    if (status != HAL_OK)
    {
        return status;
    }

    MyIIC_DelayUs(hiic->DelayUs);
    MyIIC_SDA_Write(hiic, GPIO_PIN_SET);
    MyIIC_DelayUs(hiic->DelayUs);

    return HAL_OK;
}

static HAL_StatusTypeDef MyIIC_WriteByte(MyIIC_HandleTypeDef *hiic, uint8_t byte)
{
    uint8_t bit;
    HAL_StatusTypeDef status;

    for (bit = 0U; bit < 8U; bit++)
    {
        if ((byte & 0x80U) != 0U)
        {
            MyIIC_SDA_Write(hiic, GPIO_PIN_SET);
        }
        else
        {
            MyIIC_SDA_Write(hiic, GPIO_PIN_RESET);
        }

        MyIIC_DelayUs(hiic->DelayUs);
        MyIIC_SCL_Write(hiic, GPIO_PIN_SET);

        status = MyIIC_WaitLineHigh(hiic->SCL_Port, hiic->SCL_Pin, hiic->Timeout);
        if (status != HAL_OK)
        {
            return status;
        }

        MyIIC_DelayUs(hiic->DelayUs);
        MyIIC_SCL_Write(hiic, GPIO_PIN_RESET);
        MyIIC_DelayUs(hiic->DelayUs);

        byte <<= 1;
    }

    return MyIIC_WaitAck(hiic);
}

static HAL_StatusTypeDef MyIIC_ReadByte(MyIIC_HandleTypeDef *hiic, uint8_t *pValue)
{
    uint8_t bit;
    uint8_t value = 0U;
    HAL_StatusTypeDef status;

    if (pValue == NULL)
    {
        return HAL_ERROR;
    }

    MyIIC_SDA_Write(hiic, GPIO_PIN_SET);

    for (bit = 0U; bit < 8U; bit++)
    {
        value <<= 1;
        MyIIC_DelayUs(hiic->DelayUs);
        MyIIC_SCL_Write(hiic, GPIO_PIN_SET);
        status = MyIIC_WaitLineHigh(hiic->SCL_Port, hiic->SCL_Pin, hiic->Timeout);
        if (status != HAL_OK)
        {
            return status;
        }

        MyIIC_DelayUs(hiic->DelayUs);

        if (MyIIC_SDA_Read(hiic) == GPIO_PIN_SET)
        {
            value |= 0x01U;
        }

        MyIIC_SCL_Write(hiic, GPIO_PIN_RESET);
        MyIIC_DelayUs(hiic->DelayUs);
    }

    *pValue = value;

    return HAL_OK;
}

static HAL_StatusTypeDef MyIIC_WaitAck(MyIIC_HandleTypeDef *hiic)
{
    HAL_StatusTypeDef status;

    MyIIC_SDA_Write(hiic, GPIO_PIN_SET);
    MyIIC_DelayUs(hiic->DelayUs);
    MyIIC_SCL_Write(hiic, GPIO_PIN_SET);

    status = MyIIC_WaitLineHigh(hiic->SCL_Port, hiic->SCL_Pin, hiic->Timeout);
    if (status != HAL_OK)
    {
        return status;
    }

    MyIIC_DelayUs(hiic->DelayUs);
    if (MyIIC_SDA_Read(hiic) == GPIO_PIN_SET)
    {
        MyIIC_SCL_Write(hiic, GPIO_PIN_RESET);
        MyIIC_DelayUs(hiic->DelayUs);
        return HAL_ERROR;
    }

    MyIIC_SCL_Write(hiic, GPIO_PIN_RESET);
    MyIIC_DelayUs(hiic->DelayUs);

    return HAL_OK;
}

static HAL_StatusTypeDef MyIIC_SendAck(MyIIC_HandleTypeDef *hiic)
{
    HAL_StatusTypeDef status;

    MyIIC_SCL_Write(hiic, GPIO_PIN_RESET);
    MyIIC_SDA_Write(hiic, GPIO_PIN_RESET);
    MyIIC_DelayUs(hiic->DelayUs);
    MyIIC_SCL_Write(hiic, GPIO_PIN_SET);

    status = MyIIC_WaitLineHigh(hiic->SCL_Port, hiic->SCL_Pin, hiic->Timeout);
    if (status != HAL_OK)
    {
        return status;
    }

    MyIIC_DelayUs(hiic->DelayUs);
    MyIIC_SCL_Write(hiic, GPIO_PIN_RESET);
    MyIIC_SDA_Write(hiic, GPIO_PIN_SET);
    MyIIC_DelayUs(hiic->DelayUs);

    return HAL_OK;
}

static HAL_StatusTypeDef MyIIC_SendNack(MyIIC_HandleTypeDef *hiic)
{
    HAL_StatusTypeDef status;

    MyIIC_SCL_Write(hiic, GPIO_PIN_RESET);
    MyIIC_SDA_Write(hiic, GPIO_PIN_SET);
    MyIIC_DelayUs(hiic->DelayUs);
    MyIIC_SCL_Write(hiic, GPIO_PIN_SET);

    status = MyIIC_WaitLineHigh(hiic->SCL_Port, hiic->SCL_Pin, hiic->Timeout);
    if (status != HAL_OK)
    {
        return status;
    }

    MyIIC_DelayUs(hiic->DelayUs);
    MyIIC_SCL_Write(hiic, GPIO_PIN_RESET);
    MyIIC_DelayUs(hiic->DelayUs);

    return HAL_OK;
}

static HAL_StatusTypeDef MyIIC_WriteAddress(MyIIC_HandleTypeDef *hiic,
                                            uint16_t deviceAddress7Bit,
                                            uint8_t read)
{
    uint8_t addressByte;

    addressByte = (uint8_t)((deviceAddress7Bit << 1) | (read & 0x01U));

    return MyIIC_WriteByte(hiic, addressByte);
}

static HAL_StatusTypeDef MyIIC_WriteMemAddress(MyIIC_HandleTypeDef *hiic,
                                               uint16_t memAddress,
                                               MyIIC_MemAddrSizeTypeDef memAddrSize)
{
    HAL_StatusTypeDef status;

    if (memAddrSize == MYIIC_MEMADDR_16BIT)
    {
        status = MyIIC_WriteByte(hiic, (uint8_t)(memAddress >> 8));
        if (status != HAL_OK)
        {
            return status;
        }
    }
    else if (memAddrSize != MYIIC_MEMADDR_8BIT)
    {
        return HAL_ERROR;
    }

    return MyIIC_WriteByte(hiic, (uint8_t)(memAddress & 0xFFU));
}

static HAL_StatusTypeDef MyIIC_SlaveWaitStart(MyIIC_HandleTypeDef *hiic,
                                              uint32_t timeoutMs)
{
    uint32_t tickStart;
    GPIO_PinState previousSda;
    GPIO_PinState sclState;
    GPIO_PinState sdaState;

    MyIIC_SDA_Write(hiic, GPIO_PIN_SET);
    MyIIC_SCL_Write(hiic, GPIO_PIN_SET);

    tickStart = HAL_GetTick();
    previousSda = MyIIC_SDA_Read(hiic);

    while (1)
    {
        sclState = MyIIC_SCL_Read(hiic);
        sdaState = MyIIC_SDA_Read(hiic);

        if ((sclState == GPIO_PIN_SET) && (previousSda == GPIO_PIN_SET) && (sdaState == GPIO_PIN_RESET))
        {
            return MyIIC_WaitPinState(hiic->SCL_Port, hiic->SCL_Pin, GPIO_PIN_RESET, hiic->Timeout);
        }

        previousSda = sdaState;

        if ((timeoutMs != HAL_MAX_DELAY) && ((HAL_GetTick() - tickStart) >= timeoutMs))
        {
            return HAL_TIMEOUT;
        }
    }
}

static HAL_StatusTypeDef MyIIC_SlaveReadByteRaw(MyIIC_HandleTypeDef *hiic,
                                                uint8_t *pValue,
                                                uint32_t timeoutMs)
{
    uint8_t bit;
    uint8_t value = 0U;
    HAL_StatusTypeDef status;
    uint32_t sampleDelay;

    if (pValue == NULL)
    {
        return HAL_ERROR;
    }

    sampleDelay = (hiic->DelayUs > 1U) ? (uint32_t)(hiic->DelayUs / 2U) : 1U;
    MyIIC_SDA_Write(hiic, GPIO_PIN_SET);

    for (bit = 0U; bit < 8U; bit++)
    {
        status = MyIIC_WaitPinState(hiic->SCL_Port, hiic->SCL_Pin, GPIO_PIN_SET, timeoutMs);
        if (status != HAL_OK)
        {
            return status;
        }

        MyIIC_DelayUs(sampleDelay);
        value <<= 1;

        if (MyIIC_SDA_Read(hiic) == GPIO_PIN_SET)
        {
            value |= 0x01U;
        }

        status = MyIIC_WaitPinState(hiic->SCL_Port, hiic->SCL_Pin, GPIO_PIN_RESET, timeoutMs);
        if (status != HAL_OK)
        {
            return status;
        }
    }

    *pValue = value;

    return HAL_OK;
}

static HAL_StatusTypeDef MyIIC_SlaveSendResponseBit(MyIIC_HandleTypeDef *hiic,
                                                    uint8_t ack,
                                                    uint32_t timeoutMs)
{
    HAL_StatusTypeDef status;
    uint32_t setupDelay;

    setupDelay = (hiic->DelayUs > 1U) ? (uint32_t)(hiic->DelayUs / 2U) : 1U;

    status = MyIIC_WaitPinState(hiic->SCL_Port, hiic->SCL_Pin, GPIO_PIN_RESET, timeoutMs);
    if (status != HAL_OK)
    {
        return status;
    }

    MyIIC_SDA_Write(hiic, (ack != 0U) ? GPIO_PIN_RESET : GPIO_PIN_SET);
    MyIIC_DelayUs(setupDelay);

    status = MyIIC_WaitPinState(hiic->SCL_Port, hiic->SCL_Pin, GPIO_PIN_SET, timeoutMs);
    if (status != HAL_OK)
    {
        MyIIC_SDA_Write(hiic, GPIO_PIN_SET);
        return status;
    }

    MyIIC_DelayUs(setupDelay);

    status = MyIIC_WaitPinState(hiic->SCL_Port, hiic->SCL_Pin, GPIO_PIN_RESET, timeoutMs);
    MyIIC_SDA_Write(hiic, GPIO_PIN_SET);

    return status;
}

static HAL_StatusTypeDef MyIIC_SlaveReadMasterAck(MyIIC_HandleTypeDef *hiic,
                                                  uint8_t *pIsAck,
                                                  uint32_t timeoutMs)
{
    HAL_StatusTypeDef status;
    uint32_t sampleDelay;

    if (pIsAck == NULL)
    {
        return HAL_ERROR;
    }

    sampleDelay = (hiic->DelayUs > 1U) ? (uint32_t)(hiic->DelayUs / 2U) : 1U;
    MyIIC_SDA_Write(hiic, GPIO_PIN_SET);

    status = MyIIC_WaitPinState(hiic->SCL_Port, hiic->SCL_Pin, GPIO_PIN_SET, timeoutMs);
    if (status != HAL_OK)
    {
        return status;
    }

    MyIIC_DelayUs(sampleDelay);
    *pIsAck = (MyIIC_SDA_Read(hiic) == GPIO_PIN_RESET) ? 1U : 0U;

    return MyIIC_WaitPinState(hiic->SCL_Port, hiic->SCL_Pin, GPIO_PIN_RESET, timeoutMs);
}

static HAL_StatusTypeDef MyIIC_SlaveWriteByte(MyIIC_HandleTypeDef *hiic,
                                              uint8_t byte,
                                              uint32_t timeoutMs)
{
    uint8_t bit;
    HAL_StatusTypeDef status;
    uint32_t setupDelay;

    setupDelay = (hiic->DelayUs > 1U) ? (uint32_t)(hiic->DelayUs / 2U) : 1U;

    for (bit = 0U; bit < 8U; bit++)
    {
        status = MyIIC_WaitPinState(hiic->SCL_Port, hiic->SCL_Pin, GPIO_PIN_RESET, timeoutMs);
        if (status != HAL_OK)
        {
            MyIIC_SDA_Write(hiic, GPIO_PIN_SET);
            return status;
        }

        MyIIC_SDA_Write(hiic, ((byte & 0x80U) != 0U) ? GPIO_PIN_SET : GPIO_PIN_RESET);
        MyIIC_DelayUs(setupDelay);

        status = MyIIC_WaitPinState(hiic->SCL_Port, hiic->SCL_Pin, GPIO_PIN_SET, timeoutMs);
        if (status != HAL_OK)
        {
            MyIIC_SDA_Write(hiic, GPIO_PIN_SET);
            return status;
        }

        MyIIC_DelayUs(setupDelay);

        status = MyIIC_WaitPinState(hiic->SCL_Port, hiic->SCL_Pin, GPIO_PIN_RESET, timeoutMs);
        if (status != HAL_OK)
        {
            MyIIC_SDA_Write(hiic, GPIO_PIN_SET);
            return status;
        }

        byte <<= 1;
    }

    MyIIC_SDA_Write(hiic, GPIO_PIN_SET);

    return HAL_OK;
}

static uint16_t MyIIC_StringLength16(const char *string)
{
    size_t length = strlen(string);

    if (length > 0xFFFFU)
    {
        return 0xFFFFU;
    }

    return (uint16_t)length;
}

static HAL_StatusTypeDef MyIIC_FormatAndSend(MyIIC_HandleTypeDef *hiic,
                                             uint16_t deviceAddress7Bit,
                                             uint16_t memAddress,
                                             MyIIC_MemAddrSizeTypeDef memAddrSize,
                                             uint8_t useMemAddress,
                                             const char *format,
                                             va_list args)
{
    char buffer[MYIIC_PRINTF_BUFFER_SIZE];
    int length;

    if (format == NULL)
    {
        return HAL_ERROR;
    }

    length = vsnprintf(buffer, sizeof(buffer), format, args);
    if ((length < 0) || ((uint32_t)length >= (uint32_t)sizeof(buffer)))
    {
        return HAL_ERROR;
    }

    if (useMemAddress == 0U)
    {
        return MyIIC_MasterTransmit(hiic,
                                    deviceAddress7Bit,
                                    (const uint8_t *)buffer,
                                    (uint16_t)length);
    }

    return MyIIC_MemWrite(hiic,
                          deviceAddress7Bit,
                          memAddress,
                          memAddrSize,
                          (const uint8_t *)buffer,
                          (uint16_t)length);
}
