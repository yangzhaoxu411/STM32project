#include "signal_wave_service.h"

#include <string.h>

#include "dac.h"
#include "dac_wavegen.h"

#define SIGNAL_WAVE_VREF_MV             3300U
#define SIGNAL_WAVE_LOW_MV              250.0f
#define SIGNAL_WAVE_HIGH_MV             3050.0f
#define SIGNAL_WAVE_CENTER_MV           1650.0f
#define SIGNAL_WAVE_AMPLITUDE_MV        1300.0f
#define SIGNAL_WAVE_RECTIFIED_OFFSET_MV 300.0f
#define SIGNAL_WAVE_RECTIFIED_AMP_MV    1200.0f
#define SIGNAL_WAVE_NOISE_LOW_MV        500.0f
#define SIGNAL_WAVE_NOISE_HIGH_MV       2800.0f

#define SIGNAL_WAVE_BOOT_TEST_FREQ_HZ   1000U

#define SIGNAL_WAVE_MIN_HZ              SCREEN_CTRL_SIGNAL_MIN_HZ
#define SIGNAL_WAVE_MAX_HZ              SCREEN_CTRL_SIGNAL_MAX_HZ
#define SIGNAL_WAVE_MAX_ANALOG_FREQ_HZ  5000U
#define SIGNAL_WAVE_MAX_COMPLEX_FREQ_HZ 2000U
#define SIGNAL_WAVE_MAX_PULSE_FREQ_HZ   10000U

#define SIGNAL_WAVE_DMA_IRQ_PREEMPT_PRIO 2U
#define SIGNAL_WAVE_DMA_IRQ_SUB_PRIO     0U

static TIM_HandleTypeDef g_signal_tim6;
static DMA_HandleTypeDef g_signal_dma;
static DACWG_HandleTypeDef g_signal_wavegen;
static uint8_t g_signal_service_ready;
static uint8_t g_signal_current_enabled;
static uint8_t g_signal_current_type;
static uint32_t g_signal_current_frequency;
static uint32_t g_signal_packet_count;

static const float g_signal_arbitrary_wave[] = {
    0.00f, 0.18f, 0.56f, 0.92f, 0.64f, 0.10f, -0.28f, -0.62f,
    -0.86f, -0.42f, 0.08f, 0.40f, 0.18f, -0.12f, 0.02f, 0.00f
};

volatile uint32_t g_signal_apply_attempt_count = 0U;
volatile uint32_t g_signal_apply_ok_count = 0U;
volatile uint32_t g_signal_apply_fail_count = 0U;
volatile uint32_t g_signal_last_apply_status = 0U;
volatile uint32_t g_signal_last_requested_type = 0U;
volatile uint32_t g_signal_last_requested_frequency = 0U;

static HAL_StatusTypeDef SignalWaveService_ConfigTriggerTimer(void);
static HAL_StatusTypeDef SignalWaveService_ConfigDacChannel(void);
static HAL_StatusTypeDef SignalWaveService_ConfigDma(void);
static uint32_t SignalWaveService_GetTim6ClockHz(void);
static uint32_t SignalWaveService_ClampFrequency(uint32_t frequency_hz);
static uint32_t SignalWaveService_ClampFrequencyForSignal(uint8_t signal_type, uint32_t frequency_hz);
static uint16_t SignalWaveService_SamplesPerPeriod(uint8_t signal_type, uint32_t frequency_hz);
static HAL_StatusTypeDef SignalWaveService_StartWave(uint8_t signal_type, uint32_t frequency_hz);
static HAL_StatusTypeDef SignalWaveService_ApplySignalConfig(uint8_t signal_type,
                                                             uint32_t frequency_hz,
                                                             uint8_t signal_enabled);

HAL_StatusTypeDef SignalWaveService_Init(void)
{
    HAL_StatusTypeDef status;
    uint32_t tim6_clock_hz;

    memset(&g_signal_tim6, 0, sizeof(g_signal_tim6));
    memset(&g_signal_dma, 0, sizeof(g_signal_dma));
    memset(&g_signal_wavegen, 0, sizeof(g_signal_wavegen));

    g_signal_service_ready = 0U;
    g_signal_current_enabled = 0U;
    g_signal_current_type = 0U;
    g_signal_current_frequency = 0U;
    g_signal_packet_count = 0U;
    g_signal_apply_attempt_count = 0U;
    g_signal_apply_ok_count = 0U;
    g_signal_apply_fail_count = 0U;
    g_signal_last_apply_status = (uint32_t)HAL_OK;
    g_signal_last_requested_type = 0U;
    g_signal_last_requested_frequency = 0U;

    if (SignalWaveService_ConfigTriggerTimer() != HAL_OK)
    {
        return HAL_ERROR;
    }

    if (SignalWaveService_ConfigDacChannel() != HAL_OK)
    {
        return HAL_ERROR;
    }

    if (SignalWaveService_ConfigDma() != HAL_OK)
    {
        return HAL_ERROR;
    }

    tim6_clock_hz = SignalWaveService_GetTim6ClockHz();
    if (DACWG_Init(&g_signal_wavegen,
                   &hdac,
                   &g_signal_tim6,
                   DAC_CHANNEL_1,
                   tim6_clock_hz,
                   SIGNAL_WAVE_VREF_MV) != HAL_OK)
    {
        return HAL_ERROR;
    }

    g_signal_service_ready = 1U;

    g_signal_last_requested_type = SCREEN_CTRL_SIGNAL_SQUARE;
    g_signal_last_requested_frequency = SIGNAL_WAVE_BOOT_TEST_FREQ_HZ;
    g_signal_apply_attempt_count = 1U;
    status = SignalWaveService_ApplySignalConfig(SCREEN_CTRL_SIGNAL_SQUARE,
                                                 SIGNAL_WAVE_BOOT_TEST_FREQ_HZ,
                                                 1U);
    g_signal_last_apply_status = (uint32_t)status;
    if (status == HAL_OK)
    {
        g_signal_apply_ok_count = 1U;
    }
    else
    {
        g_signal_apply_fail_count = 1U;
    }

    return status;
}

void SignalWaveService_Task(void)
{
    /* Table-driven DAC output runs autonomously through TIM6 + DMA + DAC. */
}

void SignalWaveService_HandleControlPacket(const ScreenControlPacket *packet)
{
    uint32_t clamped_frequency;
    HAL_StatusTypeDef status;

    if ((g_signal_service_ready == 0U) || (packet == NULL))
    {
        return;
    }

    g_signal_packet_count++;
    g_signal_last_requested_type = packet->signal_type;
    g_signal_last_requested_frequency = packet->frequency_hz;
    clamped_frequency = SignalWaveService_ClampFrequencyForSignal(packet->signal_type,
                                                                  packet->frequency_hz);

    if ((g_signal_current_enabled == packet->signal_enabled) &&
        (g_signal_current_type == packet->signal_type) &&
        (g_signal_current_frequency == clamped_frequency))
    {
        g_signal_last_apply_status = (uint32_t)HAL_OK;
        return;
    }

    g_signal_apply_attempt_count++;
    status = SignalWaveService_ApplySignalConfig(packet->signal_type,
                                                 clamped_frequency,
                                                 packet->signal_enabled);
    g_signal_last_apply_status = (uint32_t)status;
    if (status == HAL_OK)
    {
        g_signal_apply_ok_count++;
    }
    else
    {
        g_signal_apply_fail_count++;
    }
}

void DMA1_Stream5_IRQHandler(void)
{
    HAL_DMA_IRQHandler(&g_signal_dma);
}

void TIM6_DAC_IRQHandler(void)
{
    HAL_DAC_IRQHandler(&hdac);
}

void HAL_DAC_ConvHalfCpltCallbackCh1(DAC_HandleTypeDef *hdac_handle)
{
    (void)hdac_handle;
}

void HAL_DAC_ConvCpltCallbackCh1(DAC_HandleTypeDef *hdac_handle)
{
    DACWG_HandleConvCpltCh1(&g_signal_wavegen, hdac_handle);
}

static HAL_StatusTypeDef SignalWaveService_ConfigTriggerTimer(void)
{
    TIM_MasterConfigTypeDef master_config = {0};

    __HAL_RCC_TIM6_CLK_ENABLE();

    g_signal_tim6.Instance = TIM6;
    g_signal_tim6.Init.Prescaler = 0U;
    g_signal_tim6.Init.CounterMode = TIM_COUNTERMODE_UP;
    g_signal_tim6.Init.Period = 65535U;
    g_signal_tim6.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;

    if (HAL_TIM_Base_Init(&g_signal_tim6) != HAL_OK)
    {
        return HAL_ERROR;
    }

    master_config.MasterOutputTrigger = TIM_TRGO_UPDATE;
    master_config.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
    if (HAL_TIMEx_MasterConfigSynchronization(&g_signal_tim6, &master_config) != HAL_OK)
    {
        return HAL_ERROR;
    }

    return HAL_OK;
}

static HAL_StatusTypeDef SignalWaveService_ConfigDacChannel(void)
{
    DAC_ChannelConfTypeDef channel_config = {0};

    channel_config.DAC_Trigger = DAC_TRIGGER_T6_TRGO;
    channel_config.DAC_OutputBuffer = DAC_OUTPUTBUFFER_ENABLE;

    return HAL_DAC_ConfigChannel(&hdac, &channel_config, DAC_CHANNEL_1);
}

static HAL_StatusTypeDef SignalWaveService_ConfigDma(void)
{
    __HAL_RCC_DMA1_CLK_ENABLE();

    g_signal_dma.Instance = DMA1_Stream5;
    g_signal_dma.Init.Channel = DMA_CHANNEL_7;
    g_signal_dma.Init.Direction = DMA_MEMORY_TO_PERIPH;
    g_signal_dma.Init.PeriphInc = DMA_PINC_DISABLE;
    g_signal_dma.Init.MemInc = DMA_MINC_ENABLE;
    g_signal_dma.Init.PeriphDataAlignment = DMA_PDATAALIGN_WORD;
    g_signal_dma.Init.MemDataAlignment = DMA_MDATAALIGN_WORD;
    g_signal_dma.Init.Mode = DMA_CIRCULAR;
    g_signal_dma.Init.Priority = DMA_PRIORITY_VERY_HIGH;
    g_signal_dma.Init.FIFOMode = DMA_FIFOMODE_DISABLE;

    if (HAL_DMA_Init(&g_signal_dma) != HAL_OK)
    {
        return HAL_ERROR;
    }

    __HAL_LINKDMA(&hdac, DMA_Handle1, g_signal_dma);

    HAL_NVIC_SetPriority(DMA1_Stream5_IRQn,
                         SIGNAL_WAVE_DMA_IRQ_PREEMPT_PRIO,
                         SIGNAL_WAVE_DMA_IRQ_SUB_PRIO);
    HAL_NVIC_EnableIRQ(DMA1_Stream5_IRQn);

    return HAL_OK;
}

static uint32_t SignalWaveService_GetTim6ClockHz(void)
{
    RCC_ClkInitTypeDef clock_config;
    uint32_t flash_latency;
    uint32_t pclk1_hz;

    HAL_RCC_GetClockConfig(&clock_config, &flash_latency);
    pclk1_hz = HAL_RCC_GetPCLK1Freq();

    if (clock_config.APB1CLKDivider == RCC_HCLK_DIV1)
    {
        return pclk1_hz;
    }

    return (pclk1_hz * 2U);
}

static uint32_t SignalWaveService_ClampFrequency(uint32_t frequency_hz)
{
    if (frequency_hz < SIGNAL_WAVE_MIN_HZ)
    {
        return SIGNAL_WAVE_MIN_HZ;
    }

    if (frequency_hz > SIGNAL_WAVE_MAX_HZ)
    {
        return SIGNAL_WAVE_MAX_HZ;
    }

    return frequency_hz;
}

static uint32_t SignalWaveService_ClampFrequencyForSignal(uint8_t signal_type, uint32_t frequency_hz)
{
    uint32_t clamped_frequency = SignalWaveService_ClampFrequency(frequency_hz);
    uint32_t max_frequency;

    switch (signal_type)
    {
    case SCREEN_CTRL_SIGNAL_SINE:
    case SCREEN_CTRL_SIGNAL_TRIANGLE:
    case SCREEN_CTRL_SIGNAL_SAW_UP:
    case SCREEN_CTRL_SIGNAL_SAW_DOWN:
        max_frequency = SIGNAL_WAVE_MAX_ANALOG_FREQ_HZ;
        break;

    case SCREEN_CTRL_SIGNAL_TRAPEZOID:
    case SCREEN_CTRL_SIGNAL_STAIR:
    case SCREEN_CTRL_SIGNAL_HALF_RECTIFIED:
    case SCREEN_CTRL_SIGNAL_FULL_RECTIFIED:
    case SCREEN_CTRL_SIGNAL_EXP_RISE:
    case SCREEN_CTRL_SIGNAL_EXP_DECAY:
    case SCREEN_CTRL_SIGNAL_ARBITRARY:
        max_frequency = SIGNAL_WAVE_MAX_COMPLEX_FREQ_HZ;
        break;

    case SCREEN_CTRL_SIGNAL_PULSE:
        max_frequency = SIGNAL_WAVE_MAX_PULSE_FREQ_HZ;
        break;

    case SCREEN_CTRL_SIGNAL_NOISE:
    case SCREEN_CTRL_SIGNAL_SQUARE:
    default:
        max_frequency = SIGNAL_WAVE_MAX_HZ;
        break;
    }

    if (clamped_frequency > max_frequency)
    {
        clamped_frequency = max_frequency;
    }

    return clamped_frequency;
}

static uint16_t SignalWaveService_SamplesPerPeriod(uint8_t signal_type, uint32_t frequency_hz)
{
    switch (signal_type)
    {
    case SCREEN_CTRL_SIGNAL_SINE:
    case SCREEN_CTRL_SIGNAL_TRIANGLE:
    case SCREEN_CTRL_SIGNAL_SAW_UP:
    case SCREEN_CTRL_SIGNAL_SAW_DOWN:
        if (frequency_hz <= 500U)
        {
            return 512U;
        }
        if (frequency_hz <= 2000U)
        {
            return 256U;
        }
        return 128U;

    case SCREEN_CTRL_SIGNAL_TRAPEZOID:
    case SCREEN_CTRL_SIGNAL_STAIR:
    case SCREEN_CTRL_SIGNAL_HALF_RECTIFIED:
    case SCREEN_CTRL_SIGNAL_FULL_RECTIFIED:
    case SCREEN_CTRL_SIGNAL_EXP_RISE:
    case SCREEN_CTRL_SIGNAL_EXP_DECAY:
    case SCREEN_CTRL_SIGNAL_ARBITRARY:
        if (frequency_hz <= 500U)
        {
            return 256U;
        }
        return 128U;

    case SCREEN_CTRL_SIGNAL_PULSE:
        if (frequency_hz <= 2000U)
        {
            return 128U;
        }
        return 64U;

    case SCREEN_CTRL_SIGNAL_NOISE:
        return 256U;

    case SCREEN_CTRL_SIGNAL_SQUARE:
    default:
        if (frequency_hz <= 5000U)
        {
            return 128U;
        }
        return 64U;
    }
}   
static HAL_StatusTypeDef SignalWaveService_StartWave(uint8_t signal_type, uint32_t frequency_hz)
{
    uint16_t samples_per_period = SignalWaveService_SamplesPerPeriod(signal_type, frequency_hz);

    switch (signal_type)
    {
    case SCREEN_CTRL_SIGNAL_SINE:
        return DACWG_StartSine(&g_signal_wavegen,
                               (float)frequency_hz,
                               1200.0f,
                               SIGNAL_WAVE_CENTER_MV,
                               samples_per_period);

    case SCREEN_CTRL_SIGNAL_TRIANGLE:
        return DACWG_StartTriangle(&g_signal_wavegen,
                                   (float)frequency_hz,
                                   350.0f,
                                   2950.0f,
                                   samples_per_period);

    case SCREEN_CTRL_SIGNAL_SAW_UP:
        return DACWG_StartSawUp(&g_signal_wavegen,
                                (float)frequency_hz,
                                350.0f,
                                2950.0f,
                                samples_per_period);

    case SCREEN_CTRL_SIGNAL_SAW_DOWN:
        return DACWG_StartSawDown(&g_signal_wavegen,
                                  (float)frequency_hz,
                                  350.0f,
                                  2950.0f,
                                  samples_per_period);

    case SCREEN_CTRL_SIGNAL_PULSE:
        return DACWG_StartPulse(&g_signal_wavegen,
                                (float)frequency_hz,
                                SIGNAL_WAVE_LOW_MV,
                                SIGNAL_WAVE_HIGH_MV,
                                12.5f,
                                samples_per_period);

    case SCREEN_CTRL_SIGNAL_TRAPEZOID:
        return DACWG_StartTrapezoid(&g_signal_wavegen,
                                    (float)frequency_hz,
                                    350.0f,
                                    2950.0f,
                                    18.0f,
                                    22.0f,
                                    18.0f,
                                    samples_per_period);

    case SCREEN_CTRL_SIGNAL_STAIR:
        return DACWG_StartStair(&g_signal_wavegen,
                                (float)frequency_hz,
                                350.0f,
                                2950.0f,
                                8U,
                                samples_per_period);

    case SCREEN_CTRL_SIGNAL_HALF_RECTIFIED:
        return DACWG_StartHalfRectifiedSine(&g_signal_wavegen,
                                            (float)frequency_hz,
                                            SIGNAL_WAVE_RECTIFIED_AMP_MV,
                                            SIGNAL_WAVE_RECTIFIED_OFFSET_MV,
                                            samples_per_period);

    case SCREEN_CTRL_SIGNAL_FULL_RECTIFIED:
        return DACWG_StartFullRectifiedSine(&g_signal_wavegen,
                                            (float)frequency_hz,
                                            SIGNAL_WAVE_RECTIFIED_AMP_MV,
                                            SIGNAL_WAVE_RECTIFIED_OFFSET_MV,
                                            samples_per_period);

    case SCREEN_CTRL_SIGNAL_EXP_RISE:
        return DACWG_StartExponentialRise(&g_signal_wavegen,
                                          (float)frequency_hz,
                                          SIGNAL_WAVE_LOW_MV,
                                          SIGNAL_WAVE_HIGH_MV,
                                          5.0f,
                                          samples_per_period);

    case SCREEN_CTRL_SIGNAL_EXP_DECAY:
        return DACWG_StartExponentialDecay(&g_signal_wavegen,
                                           (float)frequency_hz,
                                           SIGNAL_WAVE_LOW_MV,
                                           SIGNAL_WAVE_HIGH_MV,
                                           5.0f,
                                           samples_per_period);

    case SCREEN_CTRL_SIGNAL_NOISE:
        return DACWG_StartNoise(&g_signal_wavegen,
                                (float)frequency_hz,
                                SIGNAL_WAVE_NOISE_LOW_MV,
                                SIGNAL_WAVE_NOISE_HIGH_MV,
                                samples_per_period,
                                0x13572468UL ^ frequency_hz);

    case SCREEN_CTRL_SIGNAL_ARBITRARY:
        return DACWG_StartArbitraryNormalized(&g_signal_wavegen,
                                              g_signal_arbitrary_wave,
                                              (uint16_t)(sizeof(g_signal_arbitrary_wave) /
                                                         sizeof(g_signal_arbitrary_wave[0])),
                                              (float)frequency_hz,
                                              1200.0f,
                                              SIGNAL_WAVE_CENTER_MV,
                                              DACWG_PLAY_CONTINUOUS);

    case SCREEN_CTRL_SIGNAL_SQUARE:
    default:
        return DACWG_StartSquare(&g_signal_wavegen,
                                 (float)frequency_hz,
                                 SIGNAL_WAVE_LOW_MV,
                                 SIGNAL_WAVE_HIGH_MV,
                                 50.0f,
                                 samples_per_period);
    }
}

static HAL_StatusTypeDef SignalWaveService_ApplySignalConfig(uint8_t signal_type,
                                                             uint32_t frequency_hz,
                                                             uint8_t signal_enabled)
{
    HAL_StatusTypeDef status;

    frequency_hz = SignalWaveService_ClampFrequencyForSignal(signal_type, frequency_hz);

    if (signal_enabled == 0U)
    {
        status = DACWG_Stop(&g_signal_wavegen);
        if (status == HAL_OK)
        {
            g_signal_current_enabled = 0U;
            g_signal_current_type = signal_type;
            g_signal_current_frequency = frequency_hz;
        }
        return status;
    }

    status = SignalWaveService_StartWave(signal_type, frequency_hz);
    if (status == HAL_OK)
    {
        g_signal_current_enabled = 1U;
        g_signal_current_type = signal_type;
        g_signal_current_frequency = frequency_hz;
    }
    else
    {
        g_signal_current_enabled = 0U;
    }

    return status;
}
