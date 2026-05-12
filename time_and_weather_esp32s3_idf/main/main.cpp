#include <Arduino.h>

#include "app_config.h"
#include "app_task.h"
#include "voice_hub.h"

namespace {
constexpr const char kFirmwareRevision[] = "2026-04-16-r5";
}

extern "C" void app_main(void)
{
    initArduino();
    Serial.begin(app::kUartBaudRate);
    Serial1.begin(app::kUartBaudRate, SERIAL_8N1, app::kUartRxPin, app::kUartTxPin);
    Serial.print(F("BOOT|proto="));
    Serial.println(app::kProtocolVersion);
    Serial.print(F("BOOT|build="));
    Serial.println(F(__DATE__ " " __TIME__));
    Serial.print(F("BOOT|fw="));
    Serial.println(kFirmwareRevision);
    Serial1.print(F("BOOT|proto="));
    Serial1.println(app::kProtocolVersion);
    Serial1.print(F("BOOT|build="));
    Serial1.println(F(__DATE__ " " __TIME__));
    Serial1.print(F("BOOT|fw="));
    Serial1.println(kFirmwareRevision);

    app::startAppTask();
    app::startNetTask();
    app::startUartTask();
    app::startVoiceHub();

    vTaskDelete(nullptr);
}
