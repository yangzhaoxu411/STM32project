#include "dac_wavegen.h"

#include <math.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/*
 * 底层实现说明：
 * 1. 连续波形：DMA 使用循环模式，波形缓存周期性重复输出
 * 2. 单次波形：DMA 使用普通模式，发送完成后在 DAC 回调中自动停止
 * 3. 波形频率由“采样率 / 采样点数”决定
 */

#define DACWG_MIN_PERIODIC_SAMPLES 8U
#define DACWG_MIN_ONESHOT_SAMPLES 2U

static HAL_StatusTypeDef DACWG_SetDmaMode(DACWG_HandleTypeDef *wg, uint32_t dma_mode);
static void DACWG_ConfigDmaInterruptMode(DACWG_HandleTypeDef *wg, DACWG_PlayMode play_mode);
static HAL_StatusTypeDef DACWG_ConfigTimerForSampleRate(DACWG_HandleTypeDef *wg, float sample_rate_hz);
static HAL_StatusTypeDef DACWG_StartBuffer(DACWG_HandleTypeDef *wg,
                                           uint16_t sample_count,
                                           float sample_rate_hz,
                                           DACWG_PlayMode play_mode);
static uint32_t DACWG_MvToRaw(const DACWG_HandleTypeDef *wg, float mv);
static HAL_StatusTypeDef DACWG_CheckRange(const DACWG_HandleTypeDef *wg, float low_mv, float high_mv);
static uint16_t DACWG_TimeToSamples(float time_ms, float sample_rate_hz);
static float DACWG_Clamp(float value, float min_value, float max_value);
static float DACWG_Lerp(float a, float b, float t);
static uint32_t DACWG_NextRand(uint32_t *state);

/* 初始化波形发生器句柄，并绑定 DAC、触发定时器和参考电压参数 */
HAL_StatusTypeDef DACWG_Init(DACWG_HandleTypeDef *wg,
                             DAC_HandleTypeDef *hdac,
                             TIM_HandleTypeDef *htim_trigger,
                             uint32_t channel,
                             uint32_t timer_clock_hz,
                             uint16_t vref_mv)
{
    if ((wg == NULL) || (hdac == NULL) || (htim_trigger == NULL) || (timer_clock_hz == 0U) || (vref_mv == 0U) ||
        ((channel != DAC_CHANNEL_1) && (channel != DAC_CHANNEL_2)))
    {
        return HAL_ERROR;
    }

    memset(wg, 0, sizeof(*wg));
    wg->hdac = hdac;
    wg->htim_trigger = htim_trigger;
    wg->channel = channel;
    wg->timer_clock_hz = timer_clock_hz;
    wg->vref_mv = vref_mv;
    wg->mode = DACWG_IDLE;

    return HAL_OK;
}

/* 停止当前波形输出，关闭定时器、DAC DMA 和 DAC 通道 */
HAL_StatusTypeDef DACWG_Stop(DACWG_HandleTypeDef *wg)
{
    if (wg == NULL)
    {
        return HAL_ERROR;
    }

    (void)HAL_TIM_Base_Stop(wg->htim_trigger);
    (void)HAL_DAC_Stop_DMA(wg->hdac, wg->channel);
    (void)HAL_DAC_Stop(wg->hdac, wg->channel);
    wg->active_length = 0U;
    wg->mode = DACWG_IDLE;

    return HAL_OK;
}

/* 按毫伏值输出固定直流电压，内部会自动换算成 DAC 原始码值 */
HAL_StatusTypeDef DACWG_OutputDcMv(DACWG_HandleTypeDef *wg, float dc_mv)
{
    if (wg == NULL)
    {
        return HAL_ERROR;
    }

    return DACWG_OutputDcRaw(wg, (uint16_t)DACWG_MvToRaw(wg, dc_mv));
}

/* 按 DAC 原始码值输出固定直流电压，并停止此前的动态波形输出 */
HAL_StatusTypeDef DACWG_OutputDcRaw(DACWG_HandleTypeDef *wg, uint16_t raw)
{
    HAL_StatusTypeDef status;

    if ((wg == NULL) || (raw > 4095U))
    {
        return HAL_ERROR;
    }

    status = DACWG_Stop(wg);
    if (status != HAL_OK)
    {
        return status;
    }

    status = HAL_DAC_SetValue(wg->hdac, wg->channel, DAC_ALIGN_12B_R, raw);
    if (status != HAL_OK)
    {
        return status;
    }

    return HAL_DAC_Start(wg->hdac, wg->channel);
}

/* 生成一个周期的正弦查表数据，并以连续模式循环输出 */
HAL_StatusTypeDef DACWG_StartSine(DACWG_HandleTypeDef *wg,
                                  float freq_hz,
                                  float amplitude_mv,
                                  float offset_mv,
                                  uint16_t samples_per_period)
{
    uint16_t i;
    float phase;

    if ((wg == NULL) || (samples_per_period < DACWG_MIN_PERIODIC_SAMPLES) ||
        (samples_per_period > DACWG_BUFFER_CAPACITY) || (freq_hz <= 0.0f))
    {
        return HAL_ERROR;
    }

    if (DACWG_CheckRange(wg, offset_mv - amplitude_mv, offset_mv + amplitude_mv) != HAL_OK)
    {
        return HAL_ERROR;
    }

    for (i = 0U; i < samples_per_period; ++i)
    {
        phase = (2.0f * (float)M_PI * (float)i) / (float)samples_per_period;
        wg->buffer[i] = DACWG_MvToRaw(wg, offset_mv + amplitude_mv * sinf(phase));
    }

    return DACWG_StartBuffer(wg,
                             samples_per_period,
                             freq_hz * (float)samples_per_period,
                             DACWG_PLAY_CONTINUOUS);
}

/* 生成占空比可调的方波查表数据，并以连续模式输出 */
HAL_StatusTypeDef DACWG_StartSquare(DACWG_HandleTypeDef *wg,
                                    float freq_hz,
                                    float low_mv,
                                    float high_mv,
                                    float duty_percent,
                                    uint16_t samples_per_period)
{
    uint16_t i;
    uint16_t high_samples;

    if ((wg == NULL) || (samples_per_period < DACWG_MIN_PERIODIC_SAMPLES) ||
        (samples_per_period > DACWG_BUFFER_CAPACITY) || (freq_hz <= 0.0f))
    {
        return HAL_ERROR;
    }

    if (DACWG_CheckRange(wg, low_mv, high_mv) != HAL_OK)
    {
        return HAL_ERROR;
    }

    duty_percent = DACWG_Clamp(duty_percent, 0.0f, 100.0f);
    high_samples = (uint16_t)(((float)samples_per_period * duty_percent) / 100.0f);
    if ((high_samples == 0U) && (duty_percent > 0.0f))
    {
        high_samples = 1U;
    }
    if ((high_samples >= samples_per_period) && (duty_percent < 100.0f))
    {
        high_samples = samples_per_period - 1U;
    }

    for (i = 0U; i < samples_per_period; ++i)
    {
        wg->buffer[i] = (i < high_samples) ? DACWG_MvToRaw(wg, high_mv) : DACWG_MvToRaw(wg, low_mv);
    }

    return DACWG_StartBuffer(wg,
                             samples_per_period,
                             freq_hz * (float)samples_per_period,
                             DACWG_PLAY_CONTINUOUS);
}

/* 生成对称三角波查表数据，并以连续模式输出 */
HAL_StatusTypeDef DACWG_StartTriangle(DACWG_HandleTypeDef *wg,
                                      float freq_hz,
                                      float low_mv,
                                      float high_mv,
                                      uint16_t samples_per_period)
{
    uint16_t i;
    float phase;
    float value;

    if ((wg == NULL) || (samples_per_period < DACWG_MIN_PERIODIC_SAMPLES) ||
        (samples_per_period > DACWG_BUFFER_CAPACITY) || (freq_hz <= 0.0f))
    {
        return HAL_ERROR;
    }

    if (DACWG_CheckRange(wg, low_mv, high_mv) != HAL_OK)
    {
        return HAL_ERROR;
    }

    for (i = 0U; i < samples_per_period; ++i)
    {
        phase = (float)i / (float)samples_per_period;
        if (phase < 0.5f)
        {
            value = DACWG_Lerp(low_mv, high_mv, phase * 2.0f);
        }
        else
        {
            value = DACWG_Lerp(high_mv, low_mv, (phase - 0.5f) * 2.0f);
        }
        wg->buffer[i] = DACWG_MvToRaw(wg, value);
    }

    return DACWG_StartBuffer(wg,
                             samples_per_period,
                             freq_hz * (float)samples_per_period,
                             DACWG_PLAY_CONTINUOUS);
}

/* 生成上升锯齿波查表数据，并以连续模式输出 */
HAL_StatusTypeDef DACWG_StartSawUp(DACWG_HandleTypeDef *wg,
                                   float freq_hz,
                                   float low_mv,
                                   float high_mv,
                                   uint16_t samples_per_period)
{
    uint16_t i;

    if ((wg == NULL) || (samples_per_period < DACWG_MIN_PERIODIC_SAMPLES) ||
        (samples_per_period > DACWG_BUFFER_CAPACITY) || (freq_hz <= 0.0f))
    {
        return HAL_ERROR;
    }

    if (DACWG_CheckRange(wg, low_mv, high_mv) != HAL_OK)
    {
        return HAL_ERROR;
    }

    for (i = 0U; i < samples_per_period; ++i)
    {
        wg->buffer[i] = DACWG_MvToRaw(wg, DACWG_Lerp(low_mv, high_mv, (float)i / (float)(samples_per_period - 1U)));
    }

    return DACWG_StartBuffer(wg,
                             samples_per_period,
                             freq_hz * (float)samples_per_period,
                             DACWG_PLAY_CONTINUOUS);
}

/* 生成下降锯齿波查表数据，并以连续模式输出 */
HAL_StatusTypeDef DACWG_StartSawDown(DACWG_HandleTypeDef *wg,
                                     float freq_hz,
                                     float low_mv,
                                     float high_mv,
                                     uint16_t samples_per_period)
{
    uint16_t i;

    if ((wg == NULL) || (samples_per_period < DACWG_MIN_PERIODIC_SAMPLES) ||
        (samples_per_period > DACWG_BUFFER_CAPACITY) || (freq_hz <= 0.0f))
    {
        return HAL_ERROR;
    }

    if (DACWG_CheckRange(wg, low_mv, high_mv) != HAL_OK)
    {
        return HAL_ERROR;
    }

    for (i = 0U; i < samples_per_period; ++i)
    {
        wg->buffer[i] = DACWG_MvToRaw(wg, DACWG_Lerp(high_mv, low_mv, (float)i / (float)(samples_per_period - 1U)));
    }

    return DACWG_StartBuffer(wg,
                             samples_per_period,
                             freq_hz * (float)samples_per_period,
                             DACWG_PLAY_CONTINUOUS);
}

/* 脉冲波本质上是低占空比方波，这里直接复用方波生成逻辑 */
HAL_StatusTypeDef DACWG_StartPulse(DACWG_HandleTypeDef *wg,
                                   float freq_hz,
                                   float low_mv,
                                   float high_mv,
                                   float duty_percent,
                                   uint16_t samples_per_period)
{
    return DACWG_StartSquare(wg, freq_hz, low_mv, high_mv, duty_percent, samples_per_period);
}

/* 生成带上升沿、平台和下降沿的梯形波查表数据，并以连续模式输出 */
HAL_StatusTypeDef DACWG_StartTrapezoid(DACWG_HandleTypeDef *wg,
                                       float freq_hz,
                                       float low_mv,
                                       float high_mv,
                                       float rise_percent,
                                       float high_percent,
                                       float fall_percent,
                                       uint16_t samples_per_period)
{
    uint16_t i;
    float phase;
    float value;

    if ((wg == NULL) || (samples_per_period < DACWG_MIN_PERIODIC_SAMPLES) ||
        (samples_per_period > DACWG_BUFFER_CAPACITY) || (freq_hz <= 0.0f))
    {
        return HAL_ERROR;
    }

    if (DACWG_CheckRange(wg, low_mv, high_mv) != HAL_OK)
    {
        return HAL_ERROR;
    }

    rise_percent = DACWG_Clamp(rise_percent, 0.0f, 100.0f);
    high_percent = DACWG_Clamp(high_percent, 0.0f, 100.0f);
    fall_percent = DACWG_Clamp(fall_percent, 0.0f, 100.0f);

    if ((rise_percent + high_percent + fall_percent) > 100.0f)
    {
        return HAL_ERROR;
    }

    for (i = 0U; i < samples_per_period; ++i)
    {
        phase = ((float)i * 100.0f) / (float)samples_per_period;
        if ((rise_percent > 0.0f) && (phase < rise_percent))
        {
            value = DACWG_Lerp(low_mv, high_mv, phase / rise_percent);
        }
        else if (phase < (rise_percent + high_percent))
        {
            value = high_mv;
        }
        else if ((fall_percent > 0.0f) && (phase < (rise_percent + high_percent + fall_percent)))
        {
            value = DACWG_Lerp(high_mv,
                               low_mv,
                               (phase - rise_percent - high_percent) / fall_percent);
        }
        else
        {
            value = low_mv;
        }
        wg->buffer[i] = DACWG_MvToRaw(wg, value);
    }

    return DACWG_StartBuffer(wg,
                             samples_per_period,
                             freq_hz * (float)samples_per_period,
                             DACWG_PLAY_CONTINUOUS);
}

/* 生成按固定级数分段的阶梯波，并以连续模式输出 */
HAL_StatusTypeDef DACWG_StartStair(DACWG_HandleTypeDef *wg,
                                   float freq_hz,
                                   float low_mv,
                                   float high_mv,
                                   uint8_t steps,
                                   uint16_t samples_per_period)
{
    uint16_t i;
    uint16_t samples_per_step;
    uint16_t current_step;
    float level;

    if ((wg == NULL) || (steps < 2U) || (samples_per_period < DACWG_MIN_PERIODIC_SAMPLES) ||
        (samples_per_period > DACWG_BUFFER_CAPACITY) || (freq_hz <= 0.0f))
    {
        return HAL_ERROR;
    }

    if (DACWG_CheckRange(wg, low_mv, high_mv) != HAL_OK)
    {
        return HAL_ERROR;
    }

    samples_per_step = samples_per_period / steps;
    if (samples_per_step == 0U)
    {
        return HAL_ERROR;
    }

    for (i = 0U; i < samples_per_period; ++i)
    {
        current_step = i / samples_per_step;
        if (current_step >= steps)
        {
            current_step = steps - 1U;
        }
        level = DACWG_Lerp(low_mv, high_mv, (float)current_step / (float)(steps - 1U));
        wg->buffer[i] = DACWG_MvToRaw(wg, level);
    }

    return DACWG_StartBuffer(wg,
                             samples_per_period,
                             freq_hz * (float)samples_per_period,
                             DACWG_PLAY_CONTINUOUS);
}

/* 生成半波整流正弦波，只保留正半周并以连续模式输出 */
HAL_StatusTypeDef DACWG_StartHalfRectifiedSine(DACWG_HandleTypeDef *wg,
                                               float freq_hz,
                                               float amplitude_mv,
                                               float offset_mv,
                                               uint16_t samples_per_period)
{
    uint16_t i;
    float phase;
    float value;

    if ((wg == NULL) || (samples_per_period < DACWG_MIN_PERIODIC_SAMPLES) ||
        (samples_per_period > DACWG_BUFFER_CAPACITY) || (freq_hz <= 0.0f))
    {
        return HAL_ERROR;
    }

    if (DACWG_CheckRange(wg, offset_mv, offset_mv + amplitude_mv) != HAL_OK)
    {
        return HAL_ERROR;
    }

    for (i = 0U; i < samples_per_period; ++i)
    {
        phase = (2.0f * (float)M_PI * (float)i) / (float)samples_per_period;
        value = sinf(phase);
        if (value < 0.0f)
        {
            value = 0.0f;
        }
        wg->buffer[i] = DACWG_MvToRaw(wg, offset_mv + amplitude_mv * value);
    }

    return DACWG_StartBuffer(wg,
                             samples_per_period,
                             freq_hz * (float)samples_per_period,
                             DACWG_PLAY_CONTINUOUS);
}

/* 生成全波整流正弦波，将负半周翻转后以连续模式输出 */
HAL_StatusTypeDef DACWG_StartFullRectifiedSine(DACWG_HandleTypeDef *wg,
                                               float freq_hz,
                                               float amplitude_mv,
                                               float offset_mv,
                                               uint16_t samples_per_period)
{
    uint16_t i;
    float phase;

    if ((wg == NULL) || (samples_per_period < DACWG_MIN_PERIODIC_SAMPLES) ||
        (samples_per_period > DACWG_BUFFER_CAPACITY) || (freq_hz <= 0.0f))
    {
        return HAL_ERROR;
    }

    if (DACWG_CheckRange(wg, offset_mv, offset_mv + amplitude_mv) != HAL_OK)
    {
        return HAL_ERROR;
    }

    for (i = 0U; i < samples_per_period; ++i)
    {
        phase = (2.0f * (float)M_PI * (float)i) / (float)samples_per_period;
        wg->buffer[i] = DACWG_MvToRaw(wg, offset_mv + amplitude_mv * fabsf(sinf(phase)));
    }

    return DACWG_StartBuffer(wg,
                             samples_per_period,
                             freq_hz * (float)samples_per_period,
                             DACWG_PLAY_CONTINUOUS);
}

/* 生成指数上升波形，可用于模拟充电类曲线 */
HAL_StatusTypeDef DACWG_StartExponentialRise(DACWG_HandleTypeDef *wg,
                                             float freq_hz,
                                             float low_mv,
                                             float high_mv,
                                             float curve,
                                             uint16_t samples_per_period)
{
    uint16_t i;
    float t;
    float norm;
    float denom;

    if ((wg == NULL) || (samples_per_period < DACWG_MIN_PERIODIC_SAMPLES) ||
        (samples_per_period > DACWG_BUFFER_CAPACITY) || (freq_hz <= 0.0f) || (curve <= 0.0f))
    {
        return HAL_ERROR;
    }

    if (DACWG_CheckRange(wg, low_mv, high_mv) != HAL_OK)
    {
        return HAL_ERROR;
    }

    denom = 1.0f - expf(-curve);
    for (i = 0U; i < samples_per_period; ++i)
    {
        t = (float)i / (float)(samples_per_period - 1U);
        norm = (1.0f - expf(-curve * t)) / denom;
        wg->buffer[i] = DACWG_MvToRaw(wg, DACWG_Lerp(low_mv, high_mv, norm));
    }

    return DACWG_StartBuffer(wg,
                             samples_per_period,
                             freq_hz * (float)samples_per_period,
                             DACWG_PLAY_CONTINUOUS);
}

/* 生成指数下降波形，可用于模拟放电类曲线 */
HAL_StatusTypeDef DACWG_StartExponentialDecay(DACWG_HandleTypeDef *wg,
                                              float freq_hz,
                                              float low_mv,
                                              float high_mv,
                                              float curve,
                                              uint16_t samples_per_period)
{
    uint16_t i;
    float t;
    float norm;
    float denom;

    if ((wg == NULL) || (samples_per_period < DACWG_MIN_PERIODIC_SAMPLES) ||
        (samples_per_period > DACWG_BUFFER_CAPACITY) || (freq_hz <= 0.0f) || (curve <= 0.0f))
    {
        return HAL_ERROR;
    }

    if (DACWG_CheckRange(wg, low_mv, high_mv) != HAL_OK)
    {
        return HAL_ERROR;
    }

    denom = 1.0f - expf(-curve);
    for (i = 0U; i < samples_per_period; ++i)
    {
        t = (float)i / (float)(samples_per_period - 1U);
        norm = (1.0f - expf(-curve * t)) / denom;
        wg->buffer[i] = DACWG_MvToRaw(wg, DACWG_Lerp(high_mv, low_mv, norm));
    }

    return DACWG_StartBuffer(wg,
                             samples_per_period,
                             freq_hz * (float)samples_per_period,
                             DACWG_PLAY_CONTINUOUS);
}

/* 生成一段伪随机噪声表，并按给定采样率循环输出 */
HAL_StatusTypeDef DACWG_StartNoise(DACWG_HandleTypeDef *wg,
                                   float sample_rate_hz,
                                   float low_mv,
                                   float high_mv,
                                   uint16_t sample_count,
                                   uint32_t seed)
{
    uint16_t i;
    uint32_t prng;
    float rand_norm;

    if ((wg == NULL) || (sample_count < DACWG_MIN_PERIODIC_SAMPLES) ||
        (sample_count > DACWG_BUFFER_CAPACITY) || (sample_rate_hz <= 0.0f))
    {
        return HAL_ERROR;
    }

    if (DACWG_CheckRange(wg, low_mv, high_mv) != HAL_OK)
    {
        return HAL_ERROR;
    }

    prng = (seed == 0U) ? 0x13579BDFU : seed;
    for (i = 0U; i < sample_count; ++i)
    {
        rand_norm = (float)(DACWG_NextRand(&prng) & 0x0FFFU) / 4095.0f;
        wg->buffer[i] = DACWG_MvToRaw(wg, DACWG_Lerp(low_mv, high_mv, rand_norm));
    }

    return DACWG_StartBuffer(wg, sample_count, sample_rate_hz, DACWG_PLAY_CONTINUOUS);
}

/* 将归一化浮点波表转换成 DAC 采样数据，并按单次或连续模式输出 */
HAL_StatusTypeDef DACWG_StartArbitraryNormalized(DACWG_HandleTypeDef *wg,
                                                 const float *samples,
                                                 uint16_t sample_count,
                                                 float freq_hz,
                                                 float amplitude_mv,
                                                 float offset_mv,
                                                 DACWG_PlayMode play_mode)
{
    uint16_t i;
    float norm;

    if ((wg == NULL) || (samples == NULL) || (sample_count < DACWG_MIN_ONESHOT_SAMPLES) ||
        (sample_count > DACWG_BUFFER_CAPACITY) || (freq_hz <= 0.0f))
    {
        return HAL_ERROR;
    }

    if (DACWG_CheckRange(wg, offset_mv - amplitude_mv, offset_mv + amplitude_mv) != HAL_OK)
    {
        return HAL_ERROR;
    }

    for (i = 0U; i < sample_count; ++i)
    {
        norm = DACWG_Clamp(samples[i], -1.0f, 1.0f);
        wg->buffer[i] = DACWG_MvToRaw(wg, offset_mv + amplitude_mv * norm);
    }

    return DACWG_StartBuffer(wg, sample_count, freq_hz * (float)sample_count, play_mode);
}

/* 直接按原始 DAC 码表输出任意波形，适合用户自行准备采样数据 */
HAL_StatusTypeDef DACWG_StartArbitraryRaw(DACWG_HandleTypeDef *wg,
                                          const uint16_t *samples,
                                          uint16_t sample_count,
                                          float sample_rate_hz,
                                          DACWG_PlayMode play_mode)
{
    uint16_t i;

    if ((wg == NULL) || (samples == NULL) || (sample_count < DACWG_MIN_ONESHOT_SAMPLES) ||
        (sample_count > DACWG_BUFFER_CAPACITY) || (sample_rate_hz <= 0.0f))
    {
        return HAL_ERROR;
    }

    for (i = 0U; i < sample_count; ++i)
    {
        if (samples[i] > 4095U)
        {
            return HAL_ERROR;
        }
        wg->buffer[i] = samples[i];
    }

    return DACWG_StartBuffer(wg, sample_count, sample_rate_hz, play_mode);
}

/* 生成一个单次阶跃波形，包含前置、保持和回落三个阶段 */
HAL_StatusTypeDef DACWG_OneShotStep(DACWG_HandleTypeDef *wg,
                                    float low_mv,
                                    float high_mv,
                                    float pre_ms,
                                    float hold_ms,
                                    float post_ms,
                                    float sample_rate_hz)
{
    uint16_t pre_samples;
    uint16_t hold_samples;
    uint16_t post_samples;
    uint16_t index;

    if ((wg == NULL) || (sample_rate_hz <= 0.0f))
    {
        return HAL_ERROR;
    }

    if (DACWG_CheckRange(wg, low_mv, high_mv) != HAL_OK)
    {
        return HAL_ERROR;
    }

    pre_samples = DACWG_TimeToSamples(pre_ms, sample_rate_hz);
    hold_samples = DACWG_TimeToSamples(hold_ms, sample_rate_hz);
    post_samples = DACWG_TimeToSamples(post_ms, sample_rate_hz);

    if ((uint32_t)pre_samples + hold_samples + post_samples > DACWG_BUFFER_CAPACITY)
    {
        return HAL_ERROR;
    }

    if (((uint32_t)pre_samples + (uint32_t)hold_samples + (uint32_t)post_samples) <
        DACWG_MIN_ONESHOT_SAMPLES)
    {
        return HAL_ERROR;
    }

    index = 0U;
    while (index < pre_samples)
    {
        wg->buffer[index++] = DACWG_MvToRaw(wg, low_mv);
    }
    while (index < (uint16_t)(pre_samples + hold_samples))
    {
        wg->buffer[index++] = DACWG_MvToRaw(wg, high_mv);
    }
    while (index < (uint16_t)(pre_samples + hold_samples + post_samples))
    {
        wg->buffer[index++] = DACWG_MvToRaw(wg, low_mv);
    }

    return DACWG_StartBuffer(wg, index, sample_rate_hz, DACWG_PLAY_ONESHOT);
}

/* 生成一个单次冲击波，本质上是带尾部基线的单次短脉冲 */
HAL_StatusTypeDef DACWG_OneShotImpulse(DACWG_HandleTypeDef *wg,
                                       float baseline_mv,
                                       float peak_mv,
                                       float width_us,
                                       float tail_us,
                                       float sample_rate_hz)
{
    float width_ms;
    float tail_ms;

    width_ms = width_us / 1000.0f;
    tail_ms = tail_us / 1000.0f;

    return DACWG_OneShotStep(wg, baseline_mv, peak_mv, 0.0f, width_ms, tail_ms, sample_rate_hz);
}

/* 生成一个单次线性斜坡波形，从起点电压平滑过渡到终点电压 */
HAL_StatusTypeDef DACWG_OneShotRamp(DACWG_HandleTypeDef *wg,
                                    float start_mv,
                                    float end_mv,
                                    float duration_ms,
                                    float sample_rate_hz)
{
    uint16_t sample_count;
    uint16_t i;

    if ((wg == NULL) || (duration_ms <= 0.0f) || (sample_rate_hz <= 0.0f))
    {
        return HAL_ERROR;
    }

    if (DACWG_CheckRange(wg, start_mv, end_mv) != HAL_OK)
    {
        return HAL_ERROR;
    }

    sample_count = DACWG_TimeToSamples(duration_ms, sample_rate_hz);
    if ((sample_count < DACWG_MIN_ONESHOT_SAMPLES) || (sample_count > DACWG_BUFFER_CAPACITY))
    {
        return HAL_ERROR;
    }

    for (i = 0U; i < sample_count; ++i)
    {
        wg->buffer[i] = DACWG_MvToRaw(wg, DACWG_Lerp(start_mv, end_mv, (float)i / (float)(sample_count - 1U)));
    }

    return DACWG_StartBuffer(wg, sample_count, sample_rate_hz, DACWG_PLAY_ONESHOT);
}

/* 生成一个单次矩形脉冲，本质上是没有前后缓冲的单次阶跃 */
HAL_StatusTypeDef DACWG_OneShotPulse(DACWG_HandleTypeDef *wg,
                                     float low_mv,
                                     float high_mv,
                                     float width_us,
                                     float sample_rate_hz)
{
    float width_ms;

    width_ms = width_us / 1000.0f;
    return DACWG_OneShotStep(wg, low_mv, high_mv, 0.0f, width_ms, 0.0f, sample_rate_hz);
}

/* 生成若干周期的单次正弦 burst，播放完成后自动停止 */
HAL_StatusTypeDef DACWG_OneShotSineBurst(DACWG_HandleTypeDef *wg,
                                         float freq_hz,
                                         float amplitude_mv,
                                         float offset_mv,
                                         uint16_t cycles,
                                         uint16_t samples_per_period)
{
    uint16_t i;
    uint16_t total_samples;
    float phase;

    if ((wg == NULL) || (cycles == 0U) || (samples_per_period < DACWG_MIN_PERIODIC_SAMPLES) ||
        (freq_hz <= 0.0f) || ((uint32_t)cycles * samples_per_period > DACWG_BUFFER_CAPACITY))
    {
        return HAL_ERROR;
    }

    if (DACWG_CheckRange(wg, offset_mv - amplitude_mv, offset_mv + amplitude_mv) != HAL_OK)
    {
        return HAL_ERROR;
    }

    total_samples = (uint16_t)((uint32_t)cycles * samples_per_period);
    for (i = 0U; i < total_samples; ++i)
    {
        phase = (2.0f * (float)M_PI * (float)i) / (float)samples_per_period;
        wg->buffer[i] = DACWG_MvToRaw(wg, offset_mv + amplitude_mv * sinf(phase));
    }

    return DACWG_StartBuffer(wg, total_samples, freq_hz * (float)samples_per_period, DACWG_PLAY_ONESHOT);
}

/* 生成单次线性扫频 chirp，用于扫频测试或系统响应测试 */
HAL_StatusTypeDef DACWG_OneShotLinearChirp(DACWG_HandleTypeDef *wg,
                                           float start_freq_hz,
                                           float end_freq_hz,
                                           float amplitude_mv,
                                           float offset_mv,
                                           float duration_ms,
                                           float sample_rate_hz)
{
    uint16_t sample_count;
    uint16_t i;
    float duration_s;
    float t;
    float k;
    float phase;

    if ((wg == NULL) || (start_freq_hz <= 0.0f) || (end_freq_hz <= 0.0f) ||
        (duration_ms <= 0.0f) || (sample_rate_hz <= 0.0f))
    {
        return HAL_ERROR;
    }

    if (DACWG_CheckRange(wg, offset_mv - amplitude_mv, offset_mv + amplitude_mv) != HAL_OK)
    {
        return HAL_ERROR;
    }

    sample_count = DACWG_TimeToSamples(duration_ms, sample_rate_hz);
    if ((sample_count < DACWG_MIN_ONESHOT_SAMPLES) || (sample_count > DACWG_BUFFER_CAPACITY))
    {
        return HAL_ERROR;
    }

    duration_s = duration_ms / 1000.0f;
    k = (end_freq_hz - start_freq_hz) / duration_s;

    for (i = 0U; i < sample_count; ++i)
    {
        t = (float)i / sample_rate_hz;
        phase = 2.0f * (float)M_PI * (start_freq_hz * t + 0.5f * k * t * t);
        wg->buffer[i] = DACWG_MvToRaw(wg, offset_mv + amplitude_mv * sinf(phase));
    }

    return DACWG_StartBuffer(wg, sample_count, sample_rate_hz, DACWG_PLAY_ONESHOT);
}

/* 在 DAC1 通道 1 的完成回调中调用，用于单次波形播放结束后的自动停机 */
void DACWG_HandleConvCpltCh1(DACWG_HandleTypeDef *wg, DAC_HandleTypeDef *hdac)
{
    if ((wg == NULL) || (hdac != wg->hdac) || (wg->channel != DAC_CHANNEL_1))
    {
        return;
    }

    if (wg->mode == DACWG_RUNNING_ONESHOT)
    {
        /* 单次波形发送结束后立即停机，避免再次输出旧数据 */
        (void)DACWG_Stop(wg);
    }
}

/* 在 DAC1 通道 2 的完成回调中调用，用于单次波形播放结束后的自动停机 */
void DACWG_HandleConvCpltCh2(DACWG_HandleTypeDef *wg, DAC_HandleTypeDef *hdac)
{
    if ((wg == NULL) || (hdac != wg->hdac) || (wg->channel != DAC_CHANNEL_2))
    {
        return;
    }

    if (wg->mode == DACWG_RUNNING_ONESHOT)
    {
        /* 单次波形发送结束后立即停机，避免再次输出旧数据 */
        (void)DACWG_Stop(wg);
    }
}

/* 根据播放模式切换 DMA 工作在普通模式或循环模式 */
static HAL_StatusTypeDef DACWG_SetDmaMode(DACWG_HandleTypeDef *wg, uint32_t dma_mode)
{
    DMA_HandleTypeDef *hdma;

    if ((wg == NULL) || (wg->hdac == NULL))
    {
        return HAL_ERROR;
    }

    hdma = (wg->channel == DAC_CHANNEL_1) ? wg->hdac->DMA_Handle1 : wg->hdac->DMA_Handle2;
    if (hdma == NULL)
    {
        return HAL_ERROR;
    }

    if (hdma->Init.Mode == dma_mode)
    {
        return HAL_OK;
    }

    /* 切换连续输出和单次输出时，需要重新初始化 DMA 模式 */
    if (HAL_DMA_DeInit(hdma) != HAL_OK)
    {
        return HAL_ERROR;
    }

    hdma->Init.Mode = dma_mode;

    if (HAL_DMA_Init(hdma) != HAL_OK)
    {
        return HAL_ERROR;
    }

    return HAL_OK;
}

/* 杩炵画娉㈠舰涓嶉渶瑕侀绻佽繘鍏?DMA 瀹屾垚涓柇锛屽惁鍒欎細鍚冩帀涓诲惊鐜椂闂淬€?*/
static void DACWG_ConfigDmaInterruptMode(DACWG_HandleTypeDef *wg, DACWG_PlayMode play_mode)
{
    DMA_HandleTypeDef *hdma;

    if ((wg == NULL) || (wg->hdac == NULL))
    {
        return;
    }

    hdma = (wg->channel == DAC_CHANNEL_1) ? wg->hdac->DMA_Handle1 : wg->hdac->DMA_Handle2;
    if (hdma == NULL)
    {
        return;
    }

    if (play_mode == DACWG_PLAY_CONTINUOUS)
    {
        hdma->XferCpltCallback = NULL;
        hdma->XferHalfCpltCallback = NULL;
        __HAL_DMA_DISABLE_IT(hdma, DMA_IT_TC);
        __HAL_DMA_DISABLE_IT(hdma, DMA_IT_HT);
    }
    else
    {
        __HAL_DMA_ENABLE_IT(hdma, DMA_IT_TC);
        __HAL_DMA_DISABLE_IT(hdma, DMA_IT_HT);
    }

    __HAL_DMA_ENABLE_IT(hdma, DMA_IT_TE);
}

/* 按目标采样率计算并配置触发定时器的分频和重装值 */
static HAL_StatusTypeDef DACWG_ConfigTimerForSampleRate(DACWG_HandleTypeDef *wg, float sample_rate_hz)
{
    double ticks_per_update;
    uint32_t prescaler;
    uint32_t autoreload;
    uint32_t candidate_psc;
    uint32_t candidate_arr;
    uint32_t best_psc;
    uint32_t best_arr;
    double best_error;
    double actual_ticks;
    double error;
    double timer_div;

    if ((wg == NULL) || (sample_rate_hz <= 0.0f))
    {
        return HAL_ERROR;
    }

    ticks_per_update = (double)wg->timer_clock_hz / (double)sample_rate_hz;
    if (ticks_per_update < 1.0)
    {
        return HAL_ERROR;
    }

    /* 将目标采样率换算成 TIM 的 PSC 和 ARR */
    prescaler = (uint32_t)(ticks_per_update / 65536.0);
    if (prescaler > 0xFFFFU)
    {
        return HAL_ERROR;
    }

    best_psc = 0xFFFFFFFFU;
    best_arr = 0U;
    best_error = 1.0e30;

    for (candidate_psc = prescaler;
         (candidate_psc <= (prescaler + 2U)) && (candidate_psc <= 0xFFFFU);
         candidate_psc++)
    {
        timer_div = ticks_per_update / (double)(candidate_psc + 1U);
        if ((timer_div < 1.0) || (timer_div > 65536.0))
        {
            continue;
        }

        candidate_arr = (uint32_t)(timer_div + 0.5);
        if ((candidate_arr == 0U) || (candidate_arr > 65536U))
        {
            continue;
        }

        actual_ticks = (double)(candidate_psc + 1U) * (double)candidate_arr;
        error = fabs(actual_ticks - ticks_per_update);
        if (error < best_error)
        {
            best_error = error;
            best_psc = candidate_psc;
            best_arr = candidate_arr;
        }
    }

    if ((best_psc == 0xFFFFFFFFU) || (best_arr == 0U))
    {
        return HAL_ERROR;
    }

    prescaler = best_psc;
    autoreload = best_arr - 1U;

    __HAL_TIM_DISABLE(wg->htim_trigger);
    __HAL_TIM_SET_PRESCALER(wg->htim_trigger, prescaler);
    __HAL_TIM_SET_AUTORELOAD(wg->htim_trigger, autoreload);
    __HAL_TIM_SET_COUNTER(wg->htim_trigger, 0U);
    if (HAL_TIM_GenerateEvent(wg->htim_trigger, TIM_EVENTSOURCE_UPDATE) != HAL_OK)
    {
        return HAL_ERROR;
    }

    return HAL_OK;
}

/* 启动一段已经准备好的采样缓存，并选择连续或单次播放模式 */
static HAL_StatusTypeDef DACWG_StartBuffer(DACWG_HandleTypeDef *wg,
                                           uint16_t sample_count,
                                           float sample_rate_hz,
                                           DACWG_PlayMode play_mode)
{
    HAL_StatusTypeDef status;
    uint32_t dma_mode;

    if ((wg == NULL) || (sample_count == 0U) || (sample_count > DACWG_BUFFER_CAPACITY))
    {
        return HAL_ERROR;
    }

    status = DACWG_Stop(wg);
    if (status != HAL_OK)
    {
        return status;
    }

    status = DACWG_ConfigTimerForSampleRate(wg, sample_rate_hz);
    if (status != HAL_OK)
    {
        return status;
    }

    dma_mode = (play_mode == DACWG_PLAY_CONTINUOUS) ? DMA_CIRCULAR : DMA_NORMAL;
    status = DACWG_SetDmaMode(wg, dma_mode);
    if (status != HAL_OK)
    {
        return status;
    }

    /* 先启动 DAC DMA，再启动定时器触发 */
    wg->active_length = sample_count;
    wg->mode = (play_mode == DACWG_PLAY_CONTINUOUS) ? DACWG_RUNNING_CONTINUOUS : DACWG_RUNNING_ONESHOT;

    status = HAL_DAC_Start_DMA(wg->hdac, wg->channel, wg->buffer, sample_count, DAC_ALIGN_12B_R);
    if (status != HAL_OK)
    {
        wg->mode = DACWG_IDLE;
        wg->active_length = 0U;
        return status;
    }

    DACWG_ConfigDmaInterruptMode(wg, play_mode);

    status = HAL_TIM_Base_Start(wg->htim_trigger);
    if (status != HAL_OK)
    {
        (void)HAL_DAC_Stop_DMA(wg->hdac, wg->channel);
        wg->mode = DACWG_IDLE;
        wg->active_length = 0U;
        return status;
    }

    return HAL_OK;
}

/* 将毫伏值换算成 12 位 DAC 原始码值，并自动限制在合法范围内 */
static uint32_t DACWG_MvToRaw(const DACWG_HandleTypeDef *wg, float mv)
{
    float clamped_mv;
    float scaled;

    if (wg == NULL)
    {
        return 0U;
    }

    clamped_mv = DACWG_Clamp(mv, 0.0f, (float)wg->vref_mv);
    scaled = (clamped_mv * 4095.0f) / (float)wg->vref_mv;

    if (scaled <= 0.0f)
    {
        return 0U;
    }

    if (scaled >= 4095.0f)
    {
        return 4095U;
    }

    return (uint32_t)(scaled + 0.5f);
}

/* 检查电压范围参数是否落在 0 到参考电压之间，且上下限顺序正确 */
static HAL_StatusTypeDef DACWG_CheckRange(const DACWG_HandleTypeDef *wg, float low_mv, float high_mv)
{
    if ((wg == NULL) || (low_mv < 0.0f) || (high_mv < 0.0f) ||
        (low_mv > (float)wg->vref_mv) || (high_mv > (float)wg->vref_mv) ||
        (low_mv > high_mv))
    {
        return HAL_ERROR;
    }

    return HAL_OK;
}

/* 将毫秒时间换算为采样点数，并做最小值和上限保护 */
static uint16_t DACWG_TimeToSamples(float time_ms, float sample_rate_hz)
{
    float sample_count;

    if (time_ms <= 0.0f)
    {
        return 0U;
    }

    sample_count = (time_ms / 1000.0f) * sample_rate_hz;
    if (sample_count <= 1.0f)
    {
        return 1U;
    }

    if (sample_count >= 65535.0f)
    {
        return 65535U;
    }

    return (uint16_t)(sample_count + 0.5f);
}

/* 对浮点值进行上下限钳位 */
static float DACWG_Clamp(float value, float min_value, float max_value)
{
    if (value < min_value)
    {
        return min_value;
    }

    if (value > max_value)
    {
        return max_value;
    }

    return value;
}

/* 线性插值函数，用于在两个电压值之间按比例过渡 */
static float DACWG_Lerp(float a, float b, float t)
{
    return a + (b - a) * t;
}

/* 简单线性同余伪随机数发生器，用于生成噪声波形 */
static uint32_t DACWG_NextRand(uint32_t *state)
{
    *state = (*state * 1664525UL) + 1013904223UL;
    return *state;
}
