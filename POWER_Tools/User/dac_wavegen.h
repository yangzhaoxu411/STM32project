#ifndef DAC_WAVEGEN_H
#define DAC_WAVEGEN_H

#include "main.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef DACWG_BUFFER_CAPACITY
#define DACWG_BUFFER_CAPACITY 2048U
#endif

/*
 * DAC 波形发生器模块
 *
 * 设计目标：
 * 1. 基于 TIM 触发 + DAC + DMA 输出波形
 * 2. 同时支持连续输出和单次输出
 * 3. 所有电压参数统一使用 mV
 * 4. 频率参数统一使用 Hz
 */

/* 当前波形发生器的运行状态 */
typedef enum
{
    DACWG_IDLE = 0U,
    DACWG_RUNNING_CONTINUOUS,
    DACWG_RUNNING_ONESHOT
} DACWG_RunMode;

/* 当前波形的播放模式 */
typedef enum
{
    DACWG_PLAY_CONTINUOUS = 0U,
    DACWG_PLAY_ONESHOT
} DACWG_PlayMode;

typedef struct
{
    DAC_HandleTypeDef *hdac;                  /* HAL DAC 句柄 */
    TIM_HandleTypeDef *htim_trigger;         /* 用于产生 TRGO 的定时器句柄 */
    uint32_t channel;                        /* DAC 通道 */
    uint32_t timer_clock_hz;                 /* 触发定时器实际输入时钟 */
    uint16_t vref_mv;                        /* DAC 满量程参考电压，单位 mV */
    volatile DACWG_RunMode mode;             /* 当前运行状态 */
    volatile uint16_t active_length;         /* 当前正在输出的采样点数 */
    uint32_t buffer[DACWG_BUFFER_CAPACITY];  /* 波形采样缓存 */
} DACWG_HandleTypeDef;

/* 初始化与基础控制 */
HAL_StatusTypeDef DACWG_Init(DACWG_HandleTypeDef *wg,
                             DAC_HandleTypeDef *hdac,
                             TIM_HandleTypeDef *htim_trigger,
                             uint32_t channel,
                             uint32_t timer_clock_hz,
                             uint16_t vref_mv);

HAL_StatusTypeDef DACWG_Stop(DACWG_HandleTypeDef *wg);
HAL_StatusTypeDef DACWG_OutputDcMv(DACWG_HandleTypeDef *wg, float dc_mv);
HAL_StatusTypeDef DACWG_OutputDcRaw(DACWG_HandleTypeDef *wg, uint16_t raw);

/* 连续波形输出 */
HAL_StatusTypeDef DACWG_StartSine(DACWG_HandleTypeDef *wg,
                                  float freq_hz,
                                  float amplitude_mv,
                                  float offset_mv,
                                  uint16_t samples_per_period);
    //正弦波 DACWG_StartSine(&g_wavegen, 1000.0f, 1200.0f, 1650.0f, 256);

HAL_StatusTypeDef DACWG_StartSquare(DACWG_HandleTypeDef *wg,
                                    float freq_hz,
                                    float low_mv,
                                    float high_mv,
                                    float duty_percent,
                                    uint16_t samples_per_period);
    //方波 DACWG_StartSquare(&g_wavegen, 5000.0f, 0.0f, 3300.0f, 50.0f, 64);

HAL_StatusTypeDef DACWG_StartTriangle(DACWG_HandleTypeDef *wg,
                                      float freq_hz,
                                      float low_mv,
                                      float high_mv,
                                      uint16_t samples_per_period);
    //三角波 DACWG_StartTriangle(&g_wavegen, 500.0f, 300.0f, 3000.0f, 256);

HAL_StatusTypeDef DACWG_StartSawUp(DACWG_HandleTypeDef *wg,
                                   float freq_hz,
                                   float low_mv,
                                   float high_mv,
                                   uint16_t samples_per_period);
    //上升锯齿波 DACWG_StartSawUp(&g_wavegen, 800.0f, 200.0f, 3000.0f, 256);

HAL_StatusTypeDef DACWG_StartSawDown(DACWG_HandleTypeDef *wg,
                                     float freq_hz,
                                     float low_mv,
                                     float high_mv,
                                     uint16_t samples_per_period);
    //下降锯齿波 DACWG_StartSawDown(&g_wavegen, 800.0f, 200.0f, 3000.0f, 256);

HAL_StatusTypeDef DACWG_StartPulse(DACWG_HandleTypeDef *wg,
                                   float freq_hz,
                                   float low_mv,
                                   float high_mv,
                                   float duty_percent,
                                   uint16_t samples_per_period);
    //可调占空比方波 DACWG_StartPulse(&g_wavegen, 2000.0f, 0.0f, 3300.0f, 10.0f, 128);

HAL_StatusTypeDef DACWG_StartTrapezoid(DACWG_HandleTypeDef *wg,
                                       float freq_hz,
                                       float low_mv,
                                       float high_mv,
                                       float rise_percent,
                                       float high_percent,
                                       float fall_percent,
                                       uint16_t samples_per_period);
    //连续输出梯形波 DACWG_StartTrapezoid(&g_wavegen, 1000.0f, 200.0f, 3000.0f, 20.0f, 30.0f, 20.0f, 256);

HAL_StatusTypeDef DACWG_StartStair(DACWG_HandleTypeDef *wg,
                                   float freq_hz,
                                   float low_mv,
                                   float high_mv,
                                   uint8_t steps,
                                   uint16_t samples_per_period);
    //连续输出阶梯波 DACWG_StartStair(&g_wavegen, 500.0f, 200.0f, 3000.0f, 8, 256);

HAL_StatusTypeDef DACWG_StartHalfRectifiedSine(DACWG_HandleTypeDef *wg,
                                               float freq_hz,
                                               float amplitude_mv,
                                               float offset_mv,
                                               uint16_t samples_per_period);
    //半波整流正弦波 DACWG_StartHalfRectifiedSine(&g_wavegen, 1000.0f, 1200.0f, 300.0f, 256);

HAL_StatusTypeDef DACWG_StartFullRectifiedSine(DACWG_HandleTypeDef *wg,
                                               float freq_hz,
                                               float amplitude_mv,
                                               float offset_mv,
                                               uint16_t samples_per_period);
    //全波整流正弦波 DACWG_StartFullRectifiedSine(&g_wavegen, 1000.0f, 1200.0f, 300.0f, 256);

HAL_StatusTypeDef DACWG_StartExponentialRise(DACWG_HandleTypeDef *wg,
                                             float freq_hz,
                                             float low_mv,
                                             float high_mv,
                                             float curve,
                                             uint16_t samples_per_period);
   //指数上升波形 DACWG_StartExponentialRise(&g_wavegen, 300.0f, 200.0f, 3000.0f, 5.0f, 256);

HAL_StatusTypeDef DACWG_StartExponentialDecay(DACWG_HandleTypeDef *wg,
                                              float freq_hz,
                                              float low_mv,
                                              float high_mv,
                                              float curve,
                                              uint16_t samples_per_period);
    //指数下降波形 DACWG_StartExponentialDecay(&g_wavegen, 300.0f, 200.0f, 3000.0f, 5.0f, 256);

HAL_StatusTypeDef DACWG_StartNoise(DACWG_HandleTypeDef *wg,
                                   float sample_rate_hz,
                                   float low_mv,
                                   float high_mv,
                                   uint16_t sample_count,
                                   uint32_t seed);
    //连续输出伪随机噪声 DACWG_StartNoise(&g_wavegen, 200000.0f, 500.0f, 2500.0f, 512, 0x12345678U);

HAL_StatusTypeDef DACWG_StartArbitraryNormalized(DACWG_HandleTypeDef *wg,
                                                 const float *samples,
                                                 uint16_t sample_count,
                                                 float freq_hz,
                                                 float amplitude_mv,
                                                 float offset_mv,
                                                 DACWG_PlayMode play_mode);
    //按归一化浮点波表输出任意波形
    // static const float g_custom_norm_wave[] =
    // {
    //     0.0f, 0.3f, 0.8f, 1.0f, 0.6f, 0.0f, -0.4f, -0.8f, -0.2f
    // };
    //
    // DACWG_StartArbitraryNormalized(&g_wavegen,
    //                                g_custom_norm_wave,
    //                                sizeof(g_custom_norm_wave) / sizeof(g_custom_norm_wave[0]),
    //                                1000.0f,
    //                                1200.0f,
    //                                1650.0f,
    //                                DACWG_PLAY_CONTINUOUS);

HAL_StatusTypeDef DACWG_StartArbitraryRaw(DACWG_HandleTypeDef *wg,
                                          const uint16_t *samples,
                                          uint16_t sample_count,
                                          float sample_rate_hz,
                                          DACWG_PlayMode play_mode);
    //按原始 DAC 码表输出任意波形。
    // static const uint16_t g_custom_raw_wave[] =
    // {
    //     2048, 2600, 3200, 3600, 3200, 2600, 2048, 1400, 900, 500, 900, 1400
    // };
    //
    // DACWG_StartArbitraryRaw(&g_wavegen,
    //                         g_custom_raw_wave,
    //                         sizeof(g_custom_raw_wave) / sizeof(g_custom_raw_wave[0]),
    //                         100000.0f,
    //                         DACWG_PLAY_CONTINUOUS);

/* 单次波形输出 */
HAL_StatusTypeDef DACWG_OneShotStep(DACWG_HandleTypeDef *wg,
                                    float low_mv,
                                    float high_mv,
                                    float pre_ms,
                                    float hold_ms,
                                    float post_ms,
                                    float sample_rate_hz);
    //单次阶跃波形。 DACWG_OneShotStep(&g_wavegen, 0.0f, 3000.0f, 1.0f, 5.0f, 2.0f, 100000.0f);

HAL_StatusTypeDef DACWG_OneShotImpulse(DACWG_HandleTypeDef *wg,
                                       float baseline_mv,
                                       float peak_mv,
                                       float width_us,
                                       float tail_us,
                                       float sample_rate_hz);
    //单次冲击信号。 DACWG_OneShotImpulse(&g_wavegen, 0.0f, 3000.0f, 20.0f, 100.0f, 1000000.0f);

HAL_StatusTypeDef DACWG_OneShotRamp(DACWG_HandleTypeDef *wg,
                                    float start_mv,
                                    float end_mv,
                                    float duration_ms,
                                    float sample_rate_hz);
    //单次线性斜坡。 DACWG_OneShotRamp(&g_wavegen, 200.0f, 3000.0f, 10.0f, 200000.0f);

HAL_StatusTypeDef DACWG_OneShotPulse(DACWG_HandleTypeDef *wg,
                                     float low_mv,
                                     float high_mv,
                                     float width_us,
                                     float sample_rate_hz);
    //单次矩形脉冲。 DACWG_OneShotPulse(&g_wavegen, 0.0f, 3300.0f, 20.0f, 1000000.0f);

HAL_StatusTypeDef DACWG_OneShotSineBurst(DACWG_HandleTypeDef *wg,
                                         float freq_hz,
                                         float amplitude_mv,
                                         float offset_mv,
                                         uint16_t cycles,
                                         uint16_t samples_per_period);
    //输出若干周期的单次正弦 burst。 DACWG_OneShotSineBurst(&g_wavegen, 2000.0f, 1000.0f, 1650.0f, 8, 128);

HAL_StatusTypeDef DACWG_OneShotLinearChirp(DACWG_HandleTypeDef *wg,
                                           float start_freq_hz,
                                           float end_freq_hz,
                                           float amplitude_mv,
                                           float offset_mv,
                                           float duration_ms,
                                           float sample_rate_hz);
    //一个单次线性扫频波形。 DACWG_OneShotLinearChirp(&g_wavegen, 500.0f, 10000.0f, 1000.0f, 1650.0f, 50.0f, 200000.0f);

/* 在 HAL DAC 完成回调里调用，用于单次波形自动停机 */
void DACWG_HandleConvCpltCh1(DACWG_HandleTypeDef *wg, DAC_HandleTypeDef *hdac);
void DACWG_HandleConvCpltCh2(DACWG_HandleTypeDef *wg, DAC_HandleTypeDef *hdac);

#ifdef __cplusplus
}
#endif

#endif
