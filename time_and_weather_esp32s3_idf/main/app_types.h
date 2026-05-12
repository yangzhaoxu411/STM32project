#pragma once

#include <Arduino.h>

#include "app_config.h"

namespace app {

struct WiFiProfile {
  String ssid;
  String password;
};

struct ButtonState {
  bool key1 = false;
  bool key2 = false;
  bool key3 = false;
};

struct WeatherState {
  bool valid = false;
  bool stale = false;
  String date;
  String time;
  String temp;
  String text;
  String dressing;
  String uv;
  String flu;
};

struct DeviceState {
  bool valid = false;
  // Cached presentation state for later layers; runtime freshness is derived
  // from lastUpdateMs so there is a single source of truth for staleness.
  bool stale = false;
  String loadTemp;
  String loadPower;
  String psuVoltage;
  String psuCurrent;
  String updatedAt;
  uint32_t lastUpdateMs = 0;
};

struct SettingsState {
  uint32_t weatherIntervalMs = kDefaultWeatherIntervalMs;
  uint32_t deviceTimeoutMs = kDefaultDeviceTimeoutMs;
  float loadTempAlarm = 65.0f;
  float loadPowerAlarm = 120.0f;
  float psuVoltageAlarm = 24.0f;
  float psuCurrentAlarm = 5.0f;
};

struct WiFiState {
  bool connected = false;
  String ssid;
  String ip;
  int32_t rssi = 0;
  WiFiProfile saved[kMaxSavedWiFi];
  uint8_t savedCount = 0;
};

struct AlarmMetricState {
  bool enabled = false;
  bool valid = false;
  bool active = false;
  float threshold = 0.0f;
  float value = 0.0f;
};

struct AlarmSnapshot {
  bool active = false;
  uint8_t count = 0;
  String summary;
  AlarmMetricState loadTemp;
  AlarmMetricState loadPower;
  AlarmMetricState psuVoltage;
  AlarmMetricState psuCurrent;
};

struct RuntimeState {
  String city = kDefaultCity;
  ButtonState buttons;
  WeatherState weather;
  DeviceState device;
  SettingsState settings;
  WiFiState wifi;
  String webUrl;
  String webMdnsUrl;
  String webPushUrl;
  String nowDate;
  String nowTime;
  bool clockSynced = false;
};

}  // namespace app
