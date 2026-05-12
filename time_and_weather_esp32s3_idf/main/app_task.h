#pragma once

#include "app_state.h"

namespace app {

struct ParsedFrame;

enum class AppCommandType {
  None,
  SetCity,
  SetButton,
  SetDeviceAll,
  SetSettings,
  SetWiFiSnapshot,
  SetWeatherSnapshot,
  SetClockState,
};

struct ChangedFlags {
  bool cityChanged = false;
  bool buttonsChanged = false;
  bool deviceChanged = false;
  bool settingsChanged = false;
  bool wifiChanged = false;
  bool weatherChanged = false;
  bool timeChanged = false;
};

struct AppCommand {
  AppCommandType type = AppCommandType::None;
  String city;
  uint8_t buttonIndex = 0;
  bool buttonState = false;
  DeviceState device;
  SettingsState settings;
  WiFiState wifi;
  WeatherState weather;
  bool clockSynced = false;
  String nowDate;
  String nowTime;
};

ChangedFlags applyCommand(RuntimeState& state, const AppCommand& command, uint32_t nowMs);
void startAppTask();
void startNetTask();
void startUartTask();
String buildStatusJson(const RuntimeState& state, uint32_t uptimeSec, bool pushConnected);
String currentStatusJson(bool pushConnected);
bool refreshWeatherNow(String& message);
bool setCityFromApi(const String& city, String& message);
bool setSettingsFromApi(const String& weatherIntervalSec,
                        const String& deviceTimeoutSec,
                        const String& loadTempAlarm,
                        const String& loadPowerAlarm,
                        const String& psuVoltageAlarm,
                        const String& psuCurrentAlarm,
                        String& message);
bool setButtonFromApi(uint8_t index, bool state, String& message);
bool scanWifiFromApi(String& json, String& message);
bool connectWifiFromApi(const String& ssid, const String& password, String& message);
bool selectWifiFromApi(const String& ssid, String& message);
bool forgetWifiFromApi(const String& ssid, String& message);
void notifyAiState(const char* state, const char* mode, const char* source);
bool handleAiRequest(const ParsedFrame& frame, Print& replyPort);

}  // namespace app
