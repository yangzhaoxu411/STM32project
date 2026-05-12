#include "power_clock_profile.h"

static uint8_t PowerClockProfile_HsePllLooksValid(void);

HAL_StatusTypeDef PowerClockProfile_ForceReferenceClock(void)
{
    RCC_OscInitTypeDef osc_init = {0};
    RCC_ClkInitTypeDef clk_init = {0};

    /* Prefer a valid HSE+PLL runtime clock because it gives much better
       waveform frequency stability than the internal RC. Fall back to the
       known-good HSI profile only when the current HSE setup is missing or
       clearly implausible. */
    if (PowerClockProfile_HsePllLooksValid() != 0U)
    {
        return HAL_OK;
    }

    if (HAL_RCC_DeInit() != HAL_OK)
    {
        return HAL_ERROR;
    }

    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

    osc_init.OscillatorType = RCC_OSCILLATORTYPE_HSI;
    osc_init.HSIState = RCC_HSI_ON;
    osc_init.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
    osc_init.PLL.PLLState = RCC_PLL_ON;
    osc_init.PLL.PLLSource = RCC_PLLSOURCE_HSI;
    osc_init.PLL.PLLM = 8;
    osc_init.PLL.PLLN = 168;
    osc_init.PLL.PLLP = RCC_PLLP_DIV2;
    osc_init.PLL.PLLQ = 4;
    if (HAL_RCC_OscConfig(&osc_init) != HAL_OK)
    {
        return HAL_ERROR;
    }

    clk_init.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK |
                         RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    clk_init.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    clk_init.AHBCLKDivider = RCC_SYSCLK_DIV1;
    clk_init.APB1CLKDivider = RCC_HCLK_DIV4;
    clk_init.APB2CLKDivider = RCC_HCLK_DIV2;
    if (HAL_RCC_ClockConfig(&clk_init, FLASH_LATENCY_5) != HAL_OK)
    {
        return HAL_ERROR;
    }

    return HAL_OK;
}

static uint8_t PowerClockProfile_HsePllLooksValid(void)
{
    uint32_t sysclk_hz;
    uint32_t hclk_hz;
    uint32_t pclk1_hz;
    uint32_t pclk2_hz;

    if (__HAL_RCC_GET_SYSCLK_SOURCE() != RCC_CFGR_SWS_PLL)
    {
        return 0U;
    }

    if (__HAL_RCC_GET_FLAG(RCC_FLAG_HSERDY) == RESET)
    {
        return 0U;
    }

    sysclk_hz = HAL_RCC_GetSysClockFreq();
    hclk_hz = HAL_RCC_GetHCLKFreq();
    pclk1_hz = HAL_RCC_GetPCLK1Freq();
    pclk2_hz = HAL_RCC_GetPCLK2Freq();

    if ((sysclk_hz < 150000000UL) || (sysclk_hz > 180000000UL))
    {
        return 0U;
    }

    if ((hclk_hz != sysclk_hz) ||
        (pclk1_hz == 0U) ||
        (pclk2_hz == 0U))
    {
        return 0U;
    }

    return 1U;
}
