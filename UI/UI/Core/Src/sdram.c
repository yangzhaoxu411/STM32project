#include "sdram.h"
#include "fmc.h"
#include "string.h"

uint8_t SDRAM_Send_Cmd(SDRAM_HandleTypeDef *hsdram,uint8_t bankx,uint8_t cmd,uint8_t refresh,uint16_t regval)
{
    uint32_t target_bank=0;
    FMC_SDRAM_CommandTypeDef Command;

    if(bankx==1) target_bank=FMC_SDRAM_CMD_TARGET_BANK1;
    else if(bankx==2) target_bank=FMC_SDRAM_CMD_TARGET_BANK2;
    Command.CommandMode=cmd;
    Command.CommandTarget=target_bank;
    Command.AutoRefreshNumber=refresh;
    Command.ModeRegisterDefinition=regval;
    if(HAL_SDRAM_SendCommand(hsdram,&Command,0X1000)==HAL_OK)
    {
        return 0;
    }
    else return 1;
}

void SDRAM_Init(SDRAM_HandleTypeDef *hsdram)
{
    uint32_t temp=0;

    SDRAM_Send_Cmd(hsdram,1,FMC_SDRAM_CMD_CLK_ENABLE,1,0);
    HAL_Delay(1);
    SDRAM_Send_Cmd(hsdram,1,FMC_SDRAM_CMD_PALL,1,0);
    SDRAM_Send_Cmd(hsdram,1,FMC_SDRAM_CMD_AUTOREFRESH_MODE,8,0);

    temp=(uint32_t)SDRAM_MODEREG_BURST_LENGTH_1          |
              SDRAM_MODEREG_BURST_TYPE_SEQUENTIAL   |
              SDRAM_MODEREG_CAS_LATENCY_3           |
              SDRAM_MODEREG_OPERATING_MODE_STANDARD |
              SDRAM_MODEREG_WRITEBURST_MODE_SINGLE;
    SDRAM_Send_Cmd(hsdram,1,FMC_SDRAM_CMD_LOAD_MODE,1,temp);
    HAL_SDRAM_ProgramRefreshRate(hsdram,636);
}

void FMC_SDRAM_WriteBuffer(uint16_t *pBuffer,uint32_t WriteAddr,uint32_t n)
{
    for(;n!=0;n--)
    {
        *(__IO uint16_t *)(Bank5_SDRAM_ADDR+WriteAddr)=*pBuffer;
        WriteAddr+=2;
        pBuffer++;
    }
}

void FMC_SDRAM_ReadBuffer(uint16_t *pBuffer,uint32_t ReadAddr,uint32_t n)
{
    for(;n!=0;n--)
    {
        *pBuffer++=*(__IO uint16_t *)(Bank5_SDRAM_ADDR+ReadAddr);

        ReadAddr+=2;
    }
}

void LCD_Init(void)
{
    SDRAM_Init(&hsdram1);

    memset(LCD_BUFFER, 0x00, LCD_FRAMEBUFFER_SIZE);
    memset(LCD_BUFFER_BACK, 0x00, LCD_FRAMEBUFFER_SIZE);
}
