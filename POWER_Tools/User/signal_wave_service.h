#ifndef SIGNAL_WAVE_SERVICE_H
#define SIGNAL_WAVE_SERVICE_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include "screen_sync_protocol.h"

HAL_StatusTypeDef SignalWaveService_Init(void);
void SignalWaveService_Task(void);
void SignalWaveService_HandleControlPacket(const ScreenControlPacket *packet);

#ifdef __cplusplus
}
#endif

#endif
