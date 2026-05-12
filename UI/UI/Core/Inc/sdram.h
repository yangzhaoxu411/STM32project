//
// Created by 28382 on 2025/11/27.
//
#ifndef SDRAM_LTDC_SDRAM_H
#define SDRAM_LTDC_SDRAM_H

#include "main.h"

#define EXT_SDRAM_ADDR  	((uint32_t)0xC0000000)
#define EXT_SDRAM_SIZE		(32 * 1024 * 1024)

#define SDRAM_BASE 0xC0000000

#define LCD_HOR_RES             800U
#define LCD_VER_RES             480U
#define LCD_PIXEL_COUNT         (LCD_HOR_RES * LCD_VER_RES)
#define LCD_FRAMEBUFFER_SIZE    (LCD_PIXEL_COUNT * sizeof(uint16_t))
#define LCD_BUFFER_ADDR         (SDRAM_BASE)
#define LCD_BUFFER_BACK_ADDR    (SDRAM_BASE + LCD_FRAMEBUFFER_SIZE)

#define Bank5_SDRAM_ADDR    ((uint32_t)(0XC0000000))

#define SDRAM_MODEREG_BURST_LENGTH_1             ((uint16_t)0x0000)
#define SDRAM_MODEREG_BURST_LENGTH_2             ((uint16_t)0x0001)
#define SDRAM_MODEREG_BURST_LENGTH_4             ((uint16_t)0x0002)
#define SDRAM_MODEREG_BURST_LENGTH_8             ((uint16_t)0x0004)
#define SDRAM_MODEREG_BURST_TYPE_SEQUENTIAL      ((uint16_t)0x0000)
#define SDRAM_MODEREG_BURST_TYPE_INTERLEAVED     ((uint16_t)0x0008)
#define SDRAM_MODEREG_CAS_LATENCY_2              ((uint16_t)0x0020)
#define SDRAM_MODEREG_CAS_LATENCY_3              ((uint16_t)0x0030)
#define SDRAM_MODEREG_OPERATING_MODE_STANDARD    ((uint16_t)0x0000)
#define SDRAM_MODEREG_WRITEBURST_MODE_PROGRAMMED ((uint16_t)0x0000)
#define SDRAM_MODEREG_WRITEBURST_MODE_SINGLE     ((uint16_t)0x0200)

static uint16_t (*LCD_BUFFER)[LCD_HOR_RES] = (uint16_t(*)[LCD_HOR_RES])LCD_BUFFER_ADDR;
static uint16_t (*LCD_BUFFER_BACK)[LCD_HOR_RES] = (uint16_t(*)[LCD_HOR_RES])LCD_BUFFER_BACK_ADDR;

void FMC_SDRAM_WriteBuffer(uint16_t *pBuffer,uint32_t WriteAddr,uint32_t n);

void FMC_SDRAM_ReadBuffer(uint16_t *pBuffer,uint32_t ReadAddr,uint32_t n);

void SDRAM_Init(SDRAM_HandleTypeDef *hsdram);

void LCD_Init(void);

#endif //SDRAM_LTDC_SDRAM_H
