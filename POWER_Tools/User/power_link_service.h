#ifndef POWER_LINK_SERVICE_H
#define POWER_LINK_SERVICE_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include "screen_sync_protocol.h"

void PowerLinkService_Init(void);
void PowerLinkService_Task(void);
uint8_t PowerLinkService_PopControlPacket(ScreenControlPacket *packet);
void PowerLinkService_OnSoftIicExti(uint16_t gpio_pin);

#ifdef __cplusplus
}
#endif

#endif
