#ifndef __TOUCH_H__
#define __TOUCH_H__

#include "stm32f4xx_hal.h"

extern I2C_HandleTypeDef hi2c1;

#define FT5206_I2C_HANDLE      (&hi2c1)
#define FT5206_I2C_ADDR7       0x38U
#define FT5206_I2C_TIMEOUT_MS  100U

#define LCD_INT_GPIO_PORT      GPIOD
#define LCD_INT_GPIO_PIN       GPIO_PIN_11
#define LCD_INT_READ           HAL_GPIO_ReadPin(LCD_INT_GPIO_PORT, LCD_INT_GPIO_PIN)

#define LCD_RST_GPIO_PORT      GPIOD
#define LCD_RST_GPIO_PIN       GPIO_PIN_12
#define LCD_RST_ON             HAL_GPIO_WritePin(LCD_RST_GPIO_PORT, LCD_RST_GPIO_PIN, GPIO_PIN_SET)
#define LCD_RST_OFF            HAL_GPIO_WritePin(LCD_RST_GPIO_PORT, LCD_RST_GPIO_PIN, GPIO_PIN_RESET)

#define FT_DEVIDE_MODE         0x00U
#define FT_REG_NUM_FINGER      0x02U
#define FT_TP1_REG             0x03U
#define FT_TP2_REG             0x09U
#define FT_TP3_REG             0x0FU
#define FT_TP4_REG             0x15U
#define FT_TP5_REG             0x1BU
#define FT_ID_G_LIB_VERSION    0xA1U
#define FT_ID_G_MODE           0xA4U
#define FT_ID_G_THGROUP        0x80U
#define FT_ID_G_PERIODACTIVE   0x88U

#define TP_PRES_DOWN           0x80U
#define TP_CATH_PRES           0x40U
#define CT_MAX_TOUCH           5U

#define ACTIVE_WIDTH           800U
#define ACTIVE_HEIGHT          480U

/*
 * If the touch direction and the display direction are inconsistent,
 * only adjust these macros instead of rewriting the scan logic.
 */
#define TOUCH_SWAP_XY          0
#define TOUCH_MIRROR_X         0
#define TOUCH_MIRROR_Y         0

typedef struct {
    uint16_t x[CT_MAX_TOUCH];
    uint16_t y[CT_MAX_TOUCH];
    uint8_t sta;
    float xfac;
    float yfac;
    short xoff;
    short yoff;
    uint8_t touchtype;
} _m_tp_dev;

extern _m_tp_dev tp_dev;

uint8_t FT5206_Init(void);
uint8_t FT5206_WR_Reg(uint16_t reg, const uint8_t *buf, uint16_t len);
uint8_t FT5206_RD_Reg(uint16_t reg, uint8_t *buf, uint16_t len);
uint8_t FT5206_Scan(uint8_t mode);

#endif
