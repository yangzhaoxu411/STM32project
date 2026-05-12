#include "touch.h"

#include <string.h>

_m_tp_dev tp_dev;

static const uint16_t FT5206_TPX_TBL[CT_MAX_TOUCH] = {
    FT_TP1_REG,
    FT_TP2_REG,
    FT_TP3_REG,
    FT_TP4_REG,
    FT_TP5_REG
};

static void FT5206_ClearState(void)
{
    uint8_t i;

    tp_dev.sta = 0U;
    for (i = 0U; i < CT_MAX_TOUCH; i++) {
        tp_dev.x[i] = 0xFFFFU;
        tp_dev.y[i] = 0xFFFFU;
    }
}

static uint8_t FT5206_NormalizePoint(uint16_t *x, uint16_t *y)
{
    uint16_t px = *x;
    uint16_t py = *y;

#if TOUCH_SWAP_XY
    uint16_t swap = px;
    px = py;
    py = swap;
#endif

#if TOUCH_MIRROR_X
    if (px >= ACTIVE_WIDTH) {
        return 1U;
    }
    px = (ACTIVE_WIDTH - 1U) - px;
#endif

#if TOUCH_MIRROR_Y
    if (py >= ACTIVE_HEIGHT) {
        return 1U;
    }
    py = (ACTIVE_HEIGHT - 1U) - py;
#endif

    if ((px >= ACTIVE_WIDTH) || (py >= ACTIVE_HEIGHT)) {
        return 1U;
    }

    *x = px;
    *y = py;
    return 0U;
}

uint8_t FT5206_WR_Reg(uint16_t reg, const uint8_t *buf, uint16_t len)
{
    return (uint8_t)HAL_I2C_Mem_Write(
        FT5206_I2C_HANDLE,
        (uint16_t)(FT5206_I2C_ADDR7 << 1),
        (uint16_t)(reg & 0xFFU),
        I2C_MEMADD_SIZE_8BIT,
        (uint8_t *)buf,
        len,
        FT5206_I2C_TIMEOUT_MS
    );
}

uint8_t FT5206_RD_Reg(uint16_t reg, uint8_t *buf, uint16_t len)
{
    return (uint8_t)HAL_I2C_Mem_Read(
        FT5206_I2C_HANDLE,
        (uint16_t)(FT5206_I2C_ADDR7 << 1),
        (uint16_t)(reg & 0xFFU),
        I2C_MEMADD_SIZE_8BIT,
        buf,
        len,
        FT5206_I2C_TIMEOUT_MS
    );
}

uint8_t FT5206_Init(void)
{
    uint8_t value = 0U;
    uint8_t version[2] = {0U, 0U};

    LCD_RST_OFF;
    HAL_Delay(5);
    LCD_RST_ON;
    HAL_Delay(50);

    if (FT5206_WR_Reg(FT_DEVIDE_MODE, &value, 1U) != HAL_OK) {
        return 1U;
    }

    if (FT5206_WR_Reg(FT_ID_G_MODE, &value, 1U) != HAL_OK) {
        return 1U;
    }

    value = 22U;
    if (FT5206_WR_Reg(FT_ID_G_THGROUP, &value, 1U) != HAL_OK) {
        return 1U;
    }

    value = 12U;
    if (FT5206_WR_Reg(FT_ID_G_PERIODACTIVE, &value, 1U) != HAL_OK) {
        return 1U;
    }

    if (FT5206_RD_Reg(FT_ID_G_LIB_VERSION, version, sizeof(version)) != HAL_OK) {
        return 1U;
    }

    memset(&tp_dev, 0, sizeof(tp_dev));
    tp_dev.touchtype = 0U;
    FT5206_ClearState();

    return 0U;
}

uint8_t FT5206_Scan(uint8_t mode)
{
    uint8_t finger_count = 0U;
    uint8_t raw_point[4];
    uint8_t raw_index;
    uint8_t valid_count = 0U;

    (void)mode;

    if (FT5206_RD_Reg(FT_REG_NUM_FINGER, &finger_count, 1U) != HAL_OK) {
        FT5206_ClearState();
        return 0U;
    }

    finger_count &= 0x0FU;
    if ((finger_count == 0U) || (finger_count > CT_MAX_TOUCH)) {
        FT5206_ClearState();
        return 0U;
    }

    FT5206_ClearState();
    tp_dev.sta = TP_PRES_DOWN | TP_CATH_PRES;

    for (raw_index = 0U; raw_index < finger_count; raw_index++) {
        uint16_t x;
        uint16_t y;

        if (FT5206_RD_Reg(FT5206_TPX_TBL[raw_index], raw_point, sizeof(raw_point)) != HAL_OK) {
            continue;
        }

        if (tp_dev.touchtype & 0x01U) {
            y = (uint16_t)(((uint16_t)(raw_point[0] & 0x0FU) << 8) | raw_point[1]);
            x = (uint16_t)(((uint16_t)(raw_point[2] & 0x0FU) << 8) | raw_point[3]);
        } else {
            x = (uint16_t)(((uint16_t)(raw_point[0] & 0x0FU) << 8) | raw_point[1]);
            y = (uint16_t)(((uint16_t)(raw_point[2] & 0x0FU) << 8) | raw_point[3]);
        }

        if (FT5206_NormalizePoint(&x, &y) != 0U) {
            continue;
        }

        tp_dev.x[valid_count] = x;
        tp_dev.y[valid_count] = y;
        tp_dev.sta |= (uint8_t)(1U << valid_count);
        valid_count++;

        if (valid_count >= CT_MAX_TOUCH) {
            break;
        }
    }

    if (valid_count == 0U) {
        FT5206_ClearState();
        return 0U;
    }

    return 1U;
}
