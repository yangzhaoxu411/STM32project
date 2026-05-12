#include "app_task.h"

#include <Arduino.h>
#include <ESP.h>
#include <ESPmDNS.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#include <stdlib.h>
#include <time.h>

#include <string>
#include <vector>

#include "app_config.h"
#include "doubao_session.h"
#include "pcm_debug_feed.h"
#include "storage_prefs.h"
#include "uart_protocol.h"
#include "voice_hub.h"
#include "voice_state.h"
#include "weather_service.h"
#include "web_server.h"
#include "wifi_manager.h"

namespace app {

namespace {

constexpr char kWeatherApiKey[] = "SqrTR-J1YmF0kWRnR";
constexpr long kTimeZoneOffsetSeconds = 8 * 3600;
constexpr char kNtpServer1[] = "ntp1.aliyun.com";
constexpr char kNtpServer2[] = "ntp.ntsc.ac.cn";
constexpr char kNtpServer3[] = "pool.ntp.org";
constexpr time_t kValidTimeEpoch = 1700000000;
constexpr uint32_t kWiFiConnectTimeoutMs = 15000UL;
constexpr uint32_t kMinWeatherIntervalMs = 10UL * 1000UL;
constexpr uint32_t kMaxWeatherIntervalMs = 60UL * 60UL * 1000UL;
constexpr uint32_t kMinDeviceTimeoutMs = 5UL * 1000UL;
constexpr uint32_t kMaxDeviceTimeoutMs = 10UL * 60UL * 1000UL;
constexpr float kMinAlarmThreshold = 0.0f;
constexpr float kMaxLoadTempAlarm = 200.0f;
constexpr float kMaxLoadPowerAlarm = 2000.0f;
constexpr float kMaxPsuVoltageAlarm = 100.0f;
constexpr float kMaxPsuCurrentAlarm = 50.0f;

RuntimeState gState;
StoragePrefs gStorage;
WiFiManagerService gWiFiManager;
WeatherService gWeatherService(kWeatherApiKey);
WebServerService gWebServer;
SemaphoreHandle_t gStateMutex = nullptr;
bool gAppReady = false;
uint32_t gBootMs = 0;
uint32_t gLastWeatherFetchMs = 0;
VoiceRuntime gLastAiRuntime = makeDefaultVoiceRuntime();
bool gAiStatePublished = false;

const char* boolToJson(bool value) {
  return value ? "true" : "false";
}

void writeProtocolLine(Print& port, const String& line) {
  port.println(line);
}

void broadcastProtocolLine(const String& line) {
  writeProtocolLine(Serial, line);
  writeProtocolLine(Serial1, line);
}

String trimCopy(const String& value) {
  String trimmed = value;
  trimmed.trim();
  return trimmed;
}

String jsonEscape(const String& text) {
  String escaped;
  for (size_t i = 0; i < text.length(); ++i) {
    const char ch = text[i];
    switch (ch) {
      case '\\':
        escaped += "\\\\";
        break;
      case '"':
        escaped += "\\\"";
        break;
      case '\n':
        escaped += "\\n";
        break;
      case '\r':
        escaped += "\\r";
        break;
      case '\t':
        escaped += "\\t";
        break;
      default:
        escaped += ch;
        break;
    }
  }
  return escaped;
}

String floatToJson(float value, unsigned int decimals) {
  return String(value, decimals);
}

String alarmMetricJson(const AlarmMetricState& metric, unsigned int decimals) {
  String json = "{";
  json += "\"enabled\":";
  json += boolToJson(metric.enabled);
  json += ",\"valid\":";
  json += boolToJson(metric.valid);
  json += ",\"active\":";
  json += boolToJson(metric.active);
  json += ",\"threshold\":";
  json += floatToJson(metric.threshold, decimals);
  json += ",\"value\":";
  json += floatToJson(metric.value, decimals);
  json += "}";
  return json;
}

bool sameAiRuntime(const VoiceRuntime& lhs, const VoiceRuntime& rhs) {
  return lhs.state == rhs.state && lhs.mode == rhs.mode && lhs.source == rhs.source &&
         lhs.status == rhs.status;
}

String voiceModeWireOrEmpty(VoiceMode mode) {
  return mode == VoiceMode::Unknown ? "" : String(voiceModeWireText(mode));
}

String voiceSourceWireOrEmpty(VoiceSource source) {
  return source == VoiceSource::None ? "" : String(voiceSourceWireText(source));
}

const char* aiStateWireText(VoiceState state) {
  if (state == VoiceState::ListeningSingle || state == VoiceState::ListeningChat) {
    return "listening";
  }
  return voiceStateWireText(state);
}

bool takeStateLock() {
  if (gStateMutex == nullptr) {
    return true;
  }
  return xSemaphoreTake(gStateMutex, portMAX_DELAY) == pdTRUE;
}

void giveStateLock() {
  if (gStateMutex != nullptr) {
    xSemaphoreGive(gStateMutex);
  }
}

template <typename Fn>
void withStateLock(Fn fn) {
  if (!takeStateLock()) {
    return;
  }
  fn();
  giveStateLock();
}

RuntimeState snapshotState() {
  RuntimeState snapshot;
  withStateLock([&]() { snapshot = gState; });
  return snapshot;
}

void setSavedProfilesLocked(const WiFiProfile* profiles, uint8_t count) {
  gState.wifi.savedCount = count > kMaxSavedWiFi ? kMaxSavedWiFi : count;
  for (uint8_t i = 0; i < gState.wifi.savedCount; ++i) {
    gState.wifi.saved[i] = profiles[i];
  }
  for (uint8_t i = gState.wifi.savedCount; i < kMaxSavedWiFi; ++i) {
    gState.wifi.saved[i].ssid = "";
    gState.wifi.saved[i].password = "";
  }
}

void refreshClockStateLocked() {
  time_t now = 0;
  time(&now);
  if (now < kValidTimeEpoch) {
    gState.clockSynced = false;
    gState.nowDate = "";
    gState.nowTime = "";
    return;
  }

  tm timeInfo{};
  localtime_r(&now, &timeInfo);
  char dateBuffer[11] = {0};
  char timeBuffer[9] = {0};
  strftime(dateBuffer, sizeof(dateBuffer), "%Y-%m-%d", &timeInfo);
  strftime(timeBuffer, sizeof(timeBuffer), "%H:%M:%S", &timeInfo);
  gState.clockSynced = true;
  gState.nowDate = dateBuffer;
  gState.nowTime = timeBuffer;
}

void refreshWiFiStateLocked() {
  gState.wifi.connected = WiFi.status() == WL_CONNECTED;
  if (!gState.wifi.connected) {
    gState.wifi.ssid = "";
    gState.wifi.ip = "";
    gState.wifi.rssi = 0;
    gState.webUrl = "";
    gState.webMdnsUrl = "";
    gState.webPushUrl = "";
    return;
  }

  gState.wifi.ssid = WiFi.SSID();
  gState.wifi.ip = WiFi.localIP().toString();
  gState.wifi.rssi = WiFi.RSSI();
  gState.webUrl = "http://" + gState.wifi.ip;
  gState.webMdnsUrl = "http://" + String(kMdnsHost) + ".local";
  gState.webPushUrl = gState.webUrl + ":" + String(kPushPort) + "/events";
}

bool parseUnsignedLongStrict(const String& text, uint32_t& value) {
  const String trimmed = trimCopy(text);
  if (trimmed.isEmpty()) {
    return false;
  }

  char* endPtr = nullptr;
  const unsigned long parsed = strtoul(trimmed.c_str(), &endPtr, 10);
  if (endPtr == nullptr || endPtr == trimmed.c_str() || *endPtr != '\0') {
    return false;
  }

  value = static_cast<uint32_t>(parsed);
  return true;
}

bool parseFloatStrict(const String& text, float& value) {
  const String trimmed = trimCopy(text);
  if (trimmed.isEmpty()) {
    return false;
  }

  char* endPtr = nullptr;
  value = strtof(trimmed.c_str(), &endPtr);
  return endPtr != nullptr && endPtr != trimmed.c_str() && *endPtr == '\0';
}

String getFieldOrEmpty(const ParsedFrame& frame, const String& primary, const String& secondary = "") {
  if (hasField(frame, primary)) {
    return getField(frame, primary);
  }
  if (!secondary.isEmpty() && hasField(frame, secondary)) {
    return getField(frame, secondary);
  }
  return "";
}

bool splitPair(const String& payload, String& left, String& right) {
  const int comma = payload.indexOf(',');
  if (comma < 0) {
    left = payload;
    right = "";
    return false;
  }

  left = payload.substring(0, comma);
  right = payload.substring(comma + 1);
  return true;
}

int splitCsvFields(const String& payload, String fields[], int maxFields) {
  int count = 0;
  int start = 0;

  while (count < maxFields) {
    const int comma = payload.indexOf(',', start);
    if (comma < 0) {
      fields[count++] = payload.substring(start);
      break;
    }

    fields[count++] = payload.substring(start, comma);
    start = comma + 1;
  }

  return count;
}

String buildSavedNetworksJson(const RuntimeState& state) {
  String json = "[";
  for (uint8_t i = 0; i < state.wifi.savedCount; ++i) {
    if (i > 0) {
      json += ",";
    }
    json += "{\"ssid\":\"";
    json += jsonEscape(state.wifi.saved[i].ssid);
    json += "\",\"isPrimary\":";
    json += boolToJson(i == 0);
    json += "}";
  }
  json += "]";
  return json;
}

const char* wifiEncryptionToText(wifi_auth_mode_t mode) {
  switch (mode) {
    case WIFI_AUTH_OPEN:
      return "OPEN";
    case WIFI_AUTH_WEP:
      return "WEP";
    case WIFI_AUTH_WPA_PSK:
      return "WPA_PSK";
    case WIFI_AUTH_WPA2_PSK:
      return "WPA2_PSK";
    case WIFI_AUTH_WPA_WPA2_PSK:
      return "WPA_WPA2_PSK";
#ifdef WIFI_AUTH_WPA2_ENTERPRISE
    case WIFI_AUTH_WPA2_ENTERPRISE:
      return "WPA2_ENTERPRISE";
#endif
#ifdef WIFI_AUTH_WPA3_PSK
    case WIFI_AUTH_WPA3_PSK:
      return "WPA3_PSK";
#endif
#ifdef WIFI_AUTH_WPA2_WPA3_PSK
    case WIFI_AUTH_WPA2_WPA3_PSK:
      return "WPA2_WPA3_PSK";
#endif
#ifdef WIFI_AUTH_WAPI_PSK
    case WIFI_AUTH_WAPI_PSK:
      return "WAPI_PSK";
#endif
    default:
      return "UNKNOWN";
  }
}

void sendStatusEvent(const RuntimeState& state) {
  KeyValueField fields[] = {
      {"city", state.city},
      {"time", state.nowTime},
      {"wifi", state.wifi.ssid},
  };
  broadcastProtocolLine(encodeEvent("STATUS", fields, 3));
}

void sendStatusEvent() {
  sendStatusEvent(snapshotState());
}

void sendWeatherEvent(const WeatherState& weather) {
  KeyValueField fields[] = {
      {"valid", weather.valid ? "1" : "0"},
      {"stale", weather.stale ? "1" : "0"},
      {"date", weather.date},
      {"time", weather.time},
      {"temp", weather.temp},
      {"text", weather.text},
      {"dressing", weather.dressing},
      {"uv", weather.uv},
      {"flu", weather.flu},
  };
  broadcastProtocolLine(encodeEvent("WEATHER", fields, 9));
}

void sendWiFiEvent(const RuntimeState& state) {
  KeyValueField fields[] = {
      {"connected", state.wifi.connected ? "1" : "0"},
      {"ssid", state.wifi.ssid},
      {"ip", state.wifi.ip},
      {"rssi", String(state.wifi.rssi)},
  };
  broadcastProtocolLine(encodeEvent("WIFI", fields, 4));
}

void sendSettingsEvent(const RuntimeState& state) {
  KeyValueField fields[] = {
      {"weatherIntervalSec", String(state.settings.weatherIntervalMs / 1000UL)},
      {"deviceTimeoutSec", String(state.settings.deviceTimeoutMs / 1000UL)},
      {"loadTempAlarm", String(state.settings.loadTempAlarm, 1)},
      {"loadPowerAlarm", String(state.settings.loadPowerAlarm, 1)},
      {"psuVoltageAlarm", String(state.settings.psuVoltageAlarm, 2)},
      {"psuCurrentAlarm", String(state.settings.psuCurrentAlarm, 2)},
  };
  broadcastProtocolLine(encodeEvent("SETTINGS", fields, 6));
}

void sendCityEvent(const RuntimeState& state) {
  KeyValueField fields[] = {
      {"city", state.city},
  };
  broadcastProtocolLine(encodeEvent("CITY", fields, 1));
}

void sendDeviceEvent(const RuntimeState& state) {
  KeyValueField fields[] = {
      {"valid", state.device.valid ? "1" : "0"},
      {"stale", state.device.stale ? "1" : "0"},
      {"loadTemp", state.device.loadTemp},
      {"loadPower", state.device.loadPower},
      {"psuVoltage", state.device.psuVoltage},
      {"psuCurrent", state.device.psuCurrent},
      {"updatedAt", state.device.updatedAt},
  };
  broadcastProtocolLine(encodeEvent("DEVICE", fields, 7));
}

void sendWebEvent(const RuntimeState& state) {
  KeyValueField fields[] = {
      {"url", state.webUrl},
      {"mdns", state.webMdnsUrl},
      {"push", state.webPushUrl},
  };
  broadcastProtocolLine(encodeEvent("WEB", fields, 3));
}

void publishAiStateIfChanged(bool force = false) {
  const VoiceRuntime runtime = currentVoiceRuntime();
  if (!force && gAiStatePublished && sameAiRuntime(runtime, gLastAiRuntime)) {
    return;
  }

  notifyAiState(aiStateWireText(runtime.state),
                voiceModeWireOrEmpty(runtime.mode).c_str(),
                voiceSourceWireOrEmpty(runtime.source).c_str());
  if (runtime.state == VoiceState::Error && !runtime.status.empty()) {
    broadcastProtocolLine(encodeError("AI_RUNTIME", runtime.status.c_str()));
  }

  gLastAiRuntime = runtime;
  gAiStatePublished = true;
}

bool sameDeviceState(const DeviceState& lhs, const DeviceState& rhs) {
  return lhs.valid == rhs.valid && lhs.stale == rhs.stale && lhs.loadTemp == rhs.loadTemp &&
         lhs.loadPower == rhs.loadPower && lhs.psuVoltage == rhs.psuVoltage &&
         lhs.psuCurrent == rhs.psuCurrent && lhs.updatedAt == rhs.updatedAt &&
         lhs.lastUpdateMs == rhs.lastUpdateMs;
}

bool sameSettingsState(const SettingsState& lhs, const SettingsState& rhs) {
  return lhs.weatherIntervalMs == rhs.weatherIntervalMs && lhs.deviceTimeoutMs == rhs.deviceTimeoutMs &&
         lhs.loadTempAlarm == rhs.loadTempAlarm && lhs.loadPowerAlarm == rhs.loadPowerAlarm &&
         lhs.psuVoltageAlarm == rhs.psuVoltageAlarm && lhs.psuCurrentAlarm == rhs.psuCurrentAlarm;
}

bool sameWeatherState(const WeatherState& lhs, const WeatherState& rhs) {
  return lhs.valid == rhs.valid && lhs.stale == rhs.stale && lhs.date == rhs.date && lhs.time == rhs.time &&
         lhs.temp == rhs.temp && lhs.text == rhs.text && lhs.dressing == rhs.dressing && lhs.uv == rhs.uv &&
         lhs.flu == rhs.flu;
}

bool sameWiFiState(const WiFiState& lhs, const WiFiState& rhs) {
  if (lhs.connected != rhs.connected || lhs.ssid != rhs.ssid || lhs.ip != rhs.ip || lhs.rssi != rhs.rssi ||
      lhs.savedCount != rhs.savedCount) {
    return false;
  }

  for (uint8_t i = 0; i < kMaxSavedWiFi; ++i) {
    if (lhs.saved[i].ssid != rhs.saved[i].ssid || lhs.saved[i].password != rhs.saved[i].password) {
      return false;
    }
  }

  return true;
}

bool sameClockState(const RuntimeState& state, const AppCommand& command) {
  return state.clockSynced == command.clockSynced && state.nowDate == command.nowDate && state.nowTime == command.nowTime;
}

void reportTaskCreateFailure(const char* taskName) {
  const String message = String("ERR|task_create_failed|task=") + taskName;
  if (Serial) {
    Serial.println(message);
  }
  if (Serial1) {
    Serial1.println(message);
  }
}

void handleRequestFrame(const ParsedFrame& frame, Print& replyPort) {
  if (isAiRequestName(frame.name)) {
    handleAiRequest(frame, replyPort);
    return;
  }

  if (frame.name == "GET_PROTO") {
    KeyValueField fields[] = {{"version", kProtocolVersion}};
    writeProtocolLine(replyPort, encodeResponse("GET_PROTO"));
    broadcastProtocolLine(encodeEvent("PROTO", fields, 1));
  } else if (frame.name == "GET_STATUS") {
    writeProtocolLine(replyPort, encodeResponse("GET_STATUS"));
    sendStatusEvent();
    sendWiFiEvent(snapshotState());
    sendCityEvent(snapshotState());
    sendWebEvent(snapshotState());
    sendDeviceEvent(snapshotState());
    sendSettingsEvent(snapshotState());
  } else if (frame.name == "GET_WEATHER") {
    writeProtocolLine(replyPort, encodeResponse("GET_WEATHER"));
    sendWeatherEvent(snapshotState().weather);
  } else if (frame.name == "GET_CITY") {
    writeProtocolLine(replyPort, encodeResponse("GET_CITY"));
    sendCityEvent(snapshotState());
  } else if (frame.name == "GET_SETTINGS") {
    writeProtocolLine(replyPort, encodeResponse("GET_SETTINGS"));
    sendSettingsEvent(snapshotState());
  } else if (frame.name == "WIFI_STATUS") {
    writeProtocolLine(replyPort, encodeResponse("WIFI_STATUS"));
    sendWiFiEvent(snapshotState());
    sendCityEvent(snapshotState());
    sendWebEvent(snapshotState());
  } else if (frame.name == "WIFI_LIST") {
    const RuntimeState state = snapshotState();
    KeyValueField fields[] = {
        {"count", String(state.wifi.savedCount)},
        {"items", urlEncodeValue(buildSavedNetworksJson(state))},
    };
    writeProtocolLine(replyPort, encodeResponse("WIFI_LIST"));
    broadcastProtocolLine(encodeEvent("WIFI_LIST", fields, 2));
  } else if (frame.name == "WIFI_SCAN") {
    String json;
    String message;
    if (!scanWifiFromApi(json, message)) {
      writeProtocolLine(replyPort, encodeError("WIFI_SCAN", message));
    } else {
      KeyValueField fields[] = {
          {"json", urlEncodeValue(json)},
      };
      writeProtocolLine(replyPort, encodeResponse("WIFI_SCAN"));
      broadcastProtocolLine(encodeEvent("WIFI_SCAN", fields, 1));
    }
  } else if (frame.name == "GET_WEB") {
    writeProtocolLine(replyPort, encodeResponse("GET_WEB"));
    sendWebEvent(snapshotState());
  } else if (frame.name == "SET_CITY") {
    String message;
    if (!setCityFromApi(getFieldOrEmpty(frame, "city"), message)) {
      writeProtocolLine(replyPort, encodeError("SET_CITY", message));
    } else {
      writeProtocolLine(replyPort, encodeResponse("SET_CITY"));
      sendStatusEvent();
    }
  } else if (frame.name == "SET_SETTINGS") {
    String message;
    if (!setSettingsFromApi(getFieldOrEmpty(frame, "weatherIntervalSec", "weather_interval_sec"),
                            getFieldOrEmpty(frame, "deviceTimeoutSec", "device_timeout_sec"),
                            getFieldOrEmpty(frame, "loadTempAlarm", "load_temp_alarm"),
                            getFieldOrEmpty(frame, "loadPowerAlarm", "load_power_alarm"),
                            getFieldOrEmpty(frame, "psuVoltageAlarm", "psu_voltage_alarm"),
                            getFieldOrEmpty(frame, "psuCurrentAlarm", "psu_current_alarm"),
                            message)) {
      writeProtocolLine(replyPort, encodeError("SET_SETTINGS", message));
    } else {
      writeProtocolLine(replyPort, encodeResponse("SET_SETTINGS"));
      sendSettingsEvent(snapshotState());
      sendStatusEvent();
    }
  } else if (frame.name == "SET_BUTTON" || frame.name == "BTN") {
    const String indexText = getFieldOrEmpty(frame, "index");
    const String stateText = getFieldOrEmpty(frame, "state");
    if (indexText.isEmpty() || stateText.isEmpty()) {
      writeProtocolLine(replyPort, encodeError(frame.name, "missing_button_args"));
    } else {
      String message;
      if (!setButtonFromApi(static_cast<uint8_t>(indexText.toInt()), stateText.toInt() != 0, message)) {
        writeProtocolLine(replyPort, encodeError(frame.name, message));
      } else {
        writeProtocolLine(replyPort, encodeResponse(frame.name));
        sendStatusEvent();
      }
    }
  } else if (frame.name == "WIFI_CONNECT") {
    String message;
    if (!connectWifiFromApi(getFieldOrEmpty(frame, "ssid"), getFieldOrEmpty(frame, "password", "pwd"), message)) {
      writeProtocolLine(replyPort, encodeError("WIFI_CONNECT", message));
    } else {
      writeProtocolLine(replyPort, encodeResponse("WIFI_CONNECT"));
      sendWiFiEvent(snapshotState());
      sendStatusEvent();
    }
  } else if (frame.name == "WIFI_SELECT") {
    String message;
    if (!selectWifiFromApi(getFieldOrEmpty(frame, "ssid"), message)) {
      writeProtocolLine(replyPort, encodeError("WIFI_SELECT", message));
    } else {
      writeProtocolLine(replyPort, encodeResponse("WIFI_SELECT"));
      sendWiFiEvent(snapshotState());
      sendStatusEvent();
    }
  } else if (frame.name == "WIFI_FORGET") {
    String message;
    if (!forgetWifiFromApi(getFieldOrEmpty(frame, "ssid"), message)) {
      writeProtocolLine(replyPort, encodeError("WIFI_FORGET", message));
    } else {
      writeProtocolLine(replyPort, encodeResponse("WIFI_FORGET"));
      sendWiFiEvent(snapshotState());
      sendStatusEvent();
    }
  } else if (frame.name == "SET_DEVICE_ALL") {
    AppCommand command;
    command.type = AppCommandType::SetDeviceAll;
    command.device.loadTemp = getFieldOrEmpty(frame, "loadTemp", "load_temp");
    command.device.loadPower = getFieldOrEmpty(frame, "loadPower", "load_power");
    command.device.psuVoltage = getFieldOrEmpty(frame, "psuVoltage", "psu_voltage");
    command.device.psuCurrent = getFieldOrEmpty(frame, "psuCurrent", "psu_current");
    command.device.updatedAt = getFieldOrEmpty(frame, "updatedAt", "updated_at");
    const String lastUpdateMs = getFieldOrEmpty(frame, "lastUpdateMs", "last_update_ms");
    command.device.lastUpdateMs = lastUpdateMs.isEmpty() ? millis() : static_cast<uint32_t>(lastUpdateMs.toInt());
    withStateLock([&]() { applyCommand(gState, command, millis()); });
    writeProtocolLine(replyPort, encodeResponse("SET_DEVICE_ALL"));
    sendDeviceEvent(snapshotState());
    sendStatusEvent();
  } else {
    writeProtocolLine(replyPort, encodeError(frame.name, "unsupported"));
  }
}

bool handleLegacyCommand(const String& line, Print& replyPort) {
  if (line == "GET_PROTO") {
    ParsedFrame frame;
    frame.name = "GET_PROTO";
    handleRequestFrame(frame, replyPort);
    return true;
  }
  if (line == "GET_STATUS" || line == "GET_WEATHER" || line == "GET_CITY" || line == "WIFI_SCAN" ||
      line == "WIFI_LIST" || line == "WIFI_STATUS" || line == "GET_SETTINGS" || line == "GET_WEB") {
    ParsedFrame frame;
    frame.name = line;
    handleRequestFrame(frame, replyPort);
    return true;
  }

  if (line.startsWith("SET_CITY,") || line.startsWith("CITY,")) {
    String message;
    const String city = urlDecodeValue(line.startsWith("SET_CITY,") ? line.substring(9) : line.substring(5));
    if (!setCityFromApi(city, message)) {
      writeProtocolLine(replyPort, encodeError("SET_CITY", message));
    } else {
      writeProtocolLine(replyPort, encodeResponse("SET_CITY"));
      sendStatusEvent();
    }
    return true;
  }

  if (line.startsWith("WIFI_CONNECT,")) {
    String ssid;
    String password;
    splitPair(line.substring(13), ssid, password);
    String message;
    if (!connectWifiFromApi(urlDecodeValue(ssid), urlDecodeValue(password), message)) {
      writeProtocolLine(replyPort, encodeError("WIFI_CONNECT", message));
    } else {
      writeProtocolLine(replyPort, encodeResponse("WIFI_CONNECT"));
      sendWiFiEvent(snapshotState());
      sendStatusEvent();
    }
    return true;
  }

  if (line.startsWith("WIFI_SELECT,")) {
    String message;
    if (!selectWifiFromApi(urlDecodeValue(line.substring(12)), message)) {
      writeProtocolLine(replyPort, encodeError("WIFI_SELECT", message));
    } else {
      writeProtocolLine(replyPort, encodeResponse("WIFI_SELECT"));
      sendWiFiEvent(snapshotState());
      sendStatusEvent();
    }
    return true;
  }

  if (line.startsWith("WIFI_FORGET,")) {
    String message;
    if (!forgetWifiFromApi(urlDecodeValue(line.substring(12)), message)) {
      writeProtocolLine(replyPort, encodeError("WIFI_FORGET", message));
    } else {
      writeProtocolLine(replyPort, encodeResponse("WIFI_FORGET"));
      sendWiFiEvent(snapshotState());
      sendStatusEvent();
    }
    return true;
  }

  if (line.startsWith("SET_SETTINGS,")) {
    String fields[6];
    if (splitCsvFields(line.substring(13), fields, 6) != 6) {
      writeProtocolLine(replyPort, encodeError("SET_SETTINGS", "missing_settings"));
      return true;
    }
    String message;
    if (!setSettingsFromApi(fields[0], fields[1], fields[2], fields[3], fields[4], fields[5], message)) {
      writeProtocolLine(replyPort, encodeError("SET_SETTINGS", message));
    } else {
      writeProtocolLine(replyPort, encodeResponse("SET_SETTINGS"));
      sendSettingsEvent(snapshotState());
      sendStatusEvent();
    }
    return true;
  }

  if (line.startsWith("BTN,")) {
    String fields[2];
    if (splitCsvFields(line.substring(4), fields, 2) != 2) {
      writeProtocolLine(replyPort, encodeError("BTN", "missing_button_args"));
      return true;
    }
    String message;
    if (!setButtonFromApi(static_cast<uint8_t>(fields[0].toInt()), fields[1].toInt() != 0, message)) {
      writeProtocolLine(replyPort, encodeError("BTN", message));
    } else {
      writeProtocolLine(replyPort, encodeResponse("BTN"));
      sendStatusEvent();
    }
    return true;
  }

  if (line.startsWith("DEVICE_ALL,")) {
    String fields[4];
    if (splitCsvFields(line.substring(11), fields, 4) != 4) {
      writeProtocolLine(replyPort, encodeError("DEVICE_ALL", "invalid_frame"));
      return true;
    }
    AppCommand command;
    command.type = AppCommandType::SetDeviceAll;
    command.device.loadTemp = urlDecodeValue(fields[0]);
    command.device.loadPower = urlDecodeValue(fields[1]);
    command.device.psuVoltage = urlDecodeValue(fields[2]);
    command.device.psuCurrent = urlDecodeValue(fields[3]);
    command.device.updatedAt = "";
    command.device.lastUpdateMs = millis();
    withStateLock([&]() { applyCommand(gState, command, millis()); });
    writeProtocolLine(replyPort, encodeResponse("DEVICE_ALL"));
    sendDeviceEvent(snapshotState());
    sendStatusEvent();
    return true;
  }

  if (line.startsWith("DEVICE,")) {
    String fields[2];
    if (splitCsvFields(line.substring(7), fields, 2) != 2) {
      writeProtocolLine(replyPort, encodeError("DEVICE", "invalid_metric"));
      return true;
    }
    RuntimeState state = snapshotState();
    AppCommand command;
    command.type = AppCommandType::SetDeviceAll;
    command.device = state.device;
    command.device.valid = true;
    command.device.lastUpdateMs = millis();
    const String key = trimCopy(fields[0]);
    const String value = urlDecodeValue(fields[1]);
    if (key == "loadTemp" || key == "load_temp") {
      command.device.loadTemp = value;
    } else if (key == "loadPower" || key == "load_power") {
      command.device.loadPower = value;
    } else if (key == "psuVoltage" || key == "psu_voltage") {
      command.device.psuVoltage = value;
    } else if (key == "psuCurrent" || key == "psu_current") {
      command.device.psuCurrent = value;
    } else if (key == "updatedAt" || key == "updated_at") {
      command.device.updatedAt = value;
    } else {
      writeProtocolLine(replyPort, encodeError("DEVICE", "invalid_metric"));
      return true;
    }

    withStateLock([&]() { applyCommand(gState, command, millis()); });
    writeProtocolLine(replyPort, encodeResponse("DEVICE"));
    sendDeviceEvent(snapshotState());
    sendStatusEvent();
    return true;
  }

  return false;
}

void processCommandLine(const String& rawLine, Print& replyPort) {
  const String line = trimCopy(rawLine);
  if (line.isEmpty()) {
    return;
  }

  ParsedFrame frame;
  if (parseFrame(line, frame) && frame.type == FrameType::Request) {
    handleRequestFrame(frame, replyPort);
    return;
  }

  if (handleLegacyCommand(line, replyPort)) {
    return;
  }

  writeProtocolLine(replyPort, encodeError("FRAME", "invalid_frame"));
}

void processPortInput(Stream& inputPort, Print& replyPort, String& lineBuffer) {
  while (inputPort.available() > 0) {
    const char ch = static_cast<char>(inputPort.read());
    if (ch == '\r') {
      continue;
    }
    if (ch != '\n') {
      lineBuffer += ch;
      continue;
    }

    processCommandLine(lineBuffer, replyPort);
    lineBuffer = "";
  }
}

void appTaskMain(void*) {
  gBootMs = millis();
  gState = makeDefaultState();
  gStateMutex = xSemaphoreCreateMutex();
  if (gStorage.begin()) {
    withStateLock([&]() { gStorage.load(gState); });
  }
  gAppReady = true;

  while (true) {
    delay(20);
  }
}

void netTaskMain(void*) {
  while (!gAppReady) {
    delay(50);
  }

  gWiFiManager.begin();

  RuntimeState startupState = snapshotState();
  WiFiProfile startupProfiles[kMaxSavedWiFi];
  uint8_t startupCount = startupState.wifi.savedCount;
  for (uint8_t i = 0; i < startupCount; ++i) {
    startupProfiles[i] = startupState.wifi.saved[i];
  }

  if (startupCount > 0 && gWiFiManager.connectAnySavedProfile(startupProfiles, startupCount, kWiFiConnectTimeoutMs)) {
    gStorage.saveWiFiProfiles(startupProfiles, startupCount);
    withStateLock([&]() {
      setSavedProfilesLocked(startupProfiles, startupCount);
      refreshWiFiStateLocked();
    });
  } else {
    withStateLock([&]() { refreshWiFiStateLocked(); });
  }

  configTime(kTimeZoneOffsetSeconds, 0, kNtpServer1, kNtpServer2, kNtpServer3);
  MDNS.begin(kMdnsHost);
  gWebServer.begin();

  bool lastConnected = false;

  while (true) {
    String city;
    uint32_t weatherIntervalMs = kDefaultWeatherIntervalMs;
    bool connected = false;
    RuntimeState stateSnapshot;

    withStateLock([&]() {
      refreshWiFiStateLocked();
      refreshClockStateLocked();
      city = gState.city;
      weatherIntervalMs = gState.settings.weatherIntervalMs;
      connected = gState.wifi.connected;
      stateSnapshot = gState;
    });

    if (connected != lastConnected) {
      sendWiFiEvent(stateSnapshot);
      sendWebEvent(stateSnapshot);
      if (connected) {
        gLastWeatherFetchMs = 0;
      }
      lastConnected = connected;
    }

    const uint32_t nowMs = millis();
    if (connected && (gLastWeatherFetchMs == 0 || nowMs - gLastWeatherFetchMs >= weatherIntervalMs)) {
      WeatherState weather;
      if (gWeatherService.fetch(city, weather)) {
        AppCommand command;
        command.type = AppCommandType::SetWeatherSnapshot;
        command.weather = weather;
        withStateLock([&]() { applyCommand(gState, command, millis()); });
        sendWeatherEvent(weather);
      } else {
        withStateLock([&]() {
          if (gState.weather.valid) {
            gState.weather.stale = true;
          }
        });
      }
      gLastWeatherFetchMs = nowMs;
    }

    gWebServer.handleClient();
    gWebServer.pushStatus(currentStatusJson(gWebServer.pushConnected()));
    delay(20);
  }
}

void uartTaskMain(void*) {
  String uartLine;
  String usbLine;

  while (!gAppReady) {
    delay(50);
  }

  while (true) {
    publishAiStateIfChanged();
    processPortInput(Serial1, Serial1, uartLine);
    processPortInput(Serial, Serial, usbLine);
    delay(10);
  }
}

}  // namespace

ChangedFlags applyCommand(RuntimeState& state, const AppCommand& command, uint32_t nowMs) {
  ChangedFlags flags;

  switch (command.type) {
    case AppCommandType::None:
      break;
    case AppCommandType::SetCity:
      if (state.city != command.city) {
        state.city = command.city;
        flags.cityChanged = true;
      }
      break;
    case AppCommandType::SetButton:
      switch (command.buttonIndex) {
        case 1:
          if (state.buttons.key1 != command.buttonState) {
            state.buttons.key1 = command.buttonState;
            flags.buttonsChanged = true;
          }
          break;
        case 2:
          if (state.buttons.key2 != command.buttonState) {
            state.buttons.key2 = command.buttonState;
            flags.buttonsChanged = true;
          }
          break;
        case 3:
          if (state.buttons.key3 != command.buttonState) {
            state.buttons.key3 = command.buttonState;
            flags.buttonsChanged = true;
          }
          break;
        default:
          break;
      }
      break;
    case AppCommandType::SetDeviceAll: {
      RuntimeState nextState = state;
      nextState.device = command.device;
      nextState.device.valid = true;
      nextState.device.stale = isDeviceDataStale(nextState, nowMs);
      if (!sameDeviceState(state.device, nextState.device)) {
        flags.deviceChanged = true;
      }
      state.device = nextState.device;
      break;
    }
    case AppCommandType::SetSettings: {
      const SettingsState previousSettings = state.settings;
      const DeviceState previousDevice = state.device;
      RuntimeState nextState = state;
      nextState.settings = command.settings;
      nextState.device.stale = isDeviceDataStale(nextState, nowMs);

      if (!sameSettingsState(previousSettings, nextState.settings)) {
        flags.settingsChanged = true;
      }
      if (!sameDeviceState(previousDevice, nextState.device)) {
        flags.deviceChanged = true;
      }

      state.settings = nextState.settings;
      state.device.stale = nextState.device.stale;
      break;
    }
    case AppCommandType::SetWiFiSnapshot:
      if (!sameWiFiState(state.wifi, command.wifi)) {
        state.wifi = command.wifi;
        flags.wifiChanged = true;
      }
      break;
    case AppCommandType::SetWeatherSnapshot:
      if (!sameWeatherState(state.weather, command.weather)) {
        state.weather = command.weather;
        flags.weatherChanged = true;
      }
      break;
    case AppCommandType::SetClockState:
      if (!sameClockState(state, command)) {
        state.clockSynced = command.clockSynced;
        state.nowDate = command.nowDate;
        state.nowTime = command.nowTime;
        flags.timeChanged = true;
      }
      break;
  }

  return flags;
}

String buildStatusJson(const RuntimeState& state, uint32_t uptimeSec, bool pushConnected) {
  const AlarmSnapshot alarms = buildAlarmSnapshot(state, millis());

  String json = "{";
  json += "\"ok\":true";
  json += ",\"protocol\":{\"version\":\"";
  json += jsonEscape(kProtocolVersion);
  json += "\"}";
  json += ",\"city\":\"";
  json += jsonEscape(state.city);
  json += "\"";
  json += ",\"now\":{\"date\":\"";
  json += jsonEscape(state.nowDate);
  json += "\",\"time\":\"";
  json += jsonEscape(state.nowTime);
  json += "\",\"synced\":";
  json += boolToJson(state.clockSynced);
  json += "}";
  json += ",\"wifi\":{\"connected\":";
  json += boolToJson(state.wifi.connected);
  json += ",\"ssid\":\"";
  json += jsonEscape(state.wifi.ssid);
  json += "\",\"ip\":\"";
  json += jsonEscape(state.wifi.ip);
  json += "\"}";
  json += ",\"weather\":{\"valid\":";
  json += boolToJson(state.weather.valid);
  json += ",\"stale\":";
  json += boolToJson(state.weather.stale);
  json += ",\"date\":\"";
  json += jsonEscape(state.weather.date);
  json += "\",\"time\":\"";
  json += jsonEscape(state.weather.time);
  json += "\",\"temp\":\"";
  json += jsonEscape(state.weather.temp);
  json += "\",\"text\":\"";
  json += jsonEscape(state.weather.text);
  json += "\",\"dressing\":\"";
  json += jsonEscape(state.weather.dressing);
  json += "\",\"uv\":\"";
  json += jsonEscape(state.weather.uv);
  json += "\",\"flu\":\"";
  json += jsonEscape(state.weather.flu);
  json += "\"}";
  json += ",\"settings\":{\"weatherIntervalSec\":";
  json += String(state.settings.weatherIntervalMs / 1000UL);
  json += ",\"deviceTimeoutSec\":";
  json += String(state.settings.deviceTimeoutMs / 1000UL);
  json += ",\"loadTempAlarm\":";
  json += floatToJson(state.settings.loadTempAlarm, 1);
  json += ",\"loadPowerAlarm\":";
  json += floatToJson(state.settings.loadPowerAlarm, 1);
  json += ",\"psuVoltageAlarm\":";
  json += floatToJson(state.settings.psuVoltageAlarm, 2);
  json += ",\"psuCurrentAlarm\":";
  json += floatToJson(state.settings.psuCurrentAlarm, 2);
  json += "}";
  json += ",\"device\":{\"valid\":";
  json += boolToJson(state.device.valid);
  json += ",\"stale\":";
  json += boolToJson(state.device.stale);
  json += ",\"loadTemp\":\"";
  json += jsonEscape(state.device.loadTemp);
  json += "\",\"loadPower\":\"";
  json += jsonEscape(state.device.loadPower);
  json += "\",\"psuVoltage\":\"";
  json += jsonEscape(state.device.psuVoltage);
  json += "\",\"psuCurrent\":\"";
  json += jsonEscape(state.device.psuCurrent);
  json += "\",\"updatedAt\":\"";
  json += jsonEscape(state.device.updatedAt);
  json += "\"}";
  json += ",\"buttons\":{\"key1\":";
  json += boolToJson(state.buttons.key1);
  json += ",\"key2\":";
  json += boolToJson(state.buttons.key2);
  json += ",\"key3\":";
  json += boolToJson(state.buttons.key3);
  json += "}";
  json += ",\"diag\":{\"uptimeSec\":";
  json += String(uptimeSec);
  json += ",\"heap\":";
  json += String(ESP.getFreeHeap());
  json += ",\"rssi\":";
  json += String(state.wifi.rssi);
  json += ",\"pushConnected\":";
  json += boolToJson(pushConnected);
  json += "}";
  json += ",\"web\":{\"url\":\"";
  json += jsonEscape(state.webUrl);
  json += "\",\"mdns\":\"";
  json += jsonEscape(state.webMdnsUrl);
  json += "\",\"push\":\"";
  json += jsonEscape(state.webPushUrl);
  json += "\"}";
  json += ",\"alarms\":{\"active\":";
  json += boolToJson(alarms.active);
  json += ",\"count\":";
  json += String(alarms.count);
  json += ",\"summary\":\"";
  json += jsonEscape(alarms.summary);
  json += "\",\"loadTemp\":";
  json += alarmMetricJson(alarms.loadTemp, 1);
  json += ",\"loadPower\":";
  json += alarmMetricJson(alarms.loadPower, 1);
  json += ",\"psuVoltage\":";
  json += alarmMetricJson(alarms.psuVoltage, 2);
  json += ",\"psuCurrent\":";
  json += alarmMetricJson(alarms.psuCurrent, 2);
  json += "}";
  json += ",\"savedNetworks\":";
  json += buildSavedNetworksJson(state);
  json += "}";
  return json;
}

String currentStatusJson(bool pushConnected) {
  return buildStatusJson(snapshotState(), (millis() - gBootMs) / 1000UL, pushConnected);
}

void notifyAiState(const char* state, const char* mode, const char* source) {
  const String stateText = state == nullptr ? "" : String(state);
  const String modeText = mode == nullptr ? "" : String(mode);
  const String sourceText = source == nullptr ? "" : String(source);
  broadcastProtocolLine(encodeAiStateEvent(stateText, modeText, sourceText));
}

bool handleAiRequest(const ParsedFrame& frame, Print& replyPort) {
  if (frame.name == "AI_START") {
    const String modeText = trimCopy(getFieldOrEmpty(frame, "mode"));
    VoiceMode mode = VoiceMode::SingleTurn;
    if (!modeText.isEmpty() && modeText != "single" && modeText != "chat") {
      writeProtocolLine(replyPort, encodeError("AI_START", "invalid_mode"));
      return false;
    }
    if (modeText == "chat") {
      mode = VoiceMode::Chat;
    }

    if (!requestVoiceStart(mode, VoiceSource::Uart)) {
      writeProtocolLine(replyPort, encodeError("AI_START", "start_failed"));
      return false;
    }

    writeProtocolLine(replyPort, encodeResponse("AI_START"));
    publishAiStateIfChanged(true);
    return true;
  }

  if (frame.name == "AI_STOP") {
    if (!requestVoiceStop(VoiceSource::Uart)) {
      writeProtocolLine(replyPort, encodeError("AI_STOP", "not_active"));
      return false;
    }

    writeProtocolLine(replyPort, encodeResponse("AI_STOP"));
    publishAiStateIfChanged(true);
    return true;
  }

  if (frame.name == "AI_ABORT") {
    if (!requestVoiceAbort(VoiceSource::Uart)) {
      writeProtocolLine(replyPort, encodeError("AI_ABORT", "not_active"));
      return false;
    }

    writeProtocolLine(replyPort, encodeResponse("AI_ABORT"));
    publishAiStateIfChanged(true);
    return true;
  }

  if (frame.name == "AI_STATUS") {
    writeProtocolLine(replyPort, encodeResponse("AI_STATUS"));
    publishAiStateIfChanged(true);
    return true;
  }

  if (frame.name == "AI_DEBUG_BEEP") {
    if (!requestVoiceDebugBeep()) {
      writeProtocolLine(replyPort, encodeError("AI_DEBUG_BEEP", "beep_failed"));
      return false;
    }

    writeProtocolLine(replyPort, encodeResponse("AI_DEBUG_BEEP"));
    KeyValueField fields[] = {
        {"result", "played"},
    };
    broadcastProtocolLine(encodeEvent("AI_DEBUG_BEEP", fields, 1));
    return true;
  }

  if (frame.name == "AI_DEBUG_MIC") {
    const VoiceDebugSnapshot debug = currentVoiceDebugSnapshot();
    if (!debug.available) {
      writeProtocolLine(replyPort, encodeError("AI_DEBUG_MIC", "not_ready"));
      return false;
    }

    writeProtocolLine(replyPort, encodeResponse("AI_DEBUG_MIC"));
    KeyValueField fields[] = {
        {"slot", String(debug.selectedSlot)},
        {"bytes", String(debug.lastMicBytesRead)},
        {"readErr", String(debug.lastReadError)},
        {"timedOut", debug.lastReadTimedOut ? "1" : "0"},
        {"timeouts", String(debug.readTimeoutCount)},
        {"peak24k", String(debug.lastMicPeak24k)},
        {"frames24k", String(debug.lastMicFrames24k)},
        {"slot0Peak", String(debug.lastMicPeakSlot0)},
        {"slot1Peak", String(debug.lastMicPeakSlot1)},
        {"peak16k", String(debug.lastMicPeak16k)},
        {"samples16k", String(debug.lastMicSamples16k)},
        {"voice", debug.frontendVoiceActive ? "1" : "0"},
        {"wake", debug.wakeWordHit ? "1" : "0"},
        {"wakeIdx", String(debug.wakeWordIndex)},
        {"volumeDb", String(debug.dataVolumeDb, 1)},
        {"fetchRet", String(debug.fetchRetValue)},
        {"wakeCount", String(debug.wakeWordCount)},
        {"cloud", debug.cloudSessionPrepared ? "1" : "0"},
    };
    broadcastProtocolLine(encodeEvent("AI_DEBUG_MIC", fields, 18));
    return true;
  }

  if (frame.name == "AI_DEBUG_FEED_PCM") {
    const String payload = getFieldOrEmpty(frame, "pcm16", "data");
    if (payload.isEmpty()) {
      writeProtocolLine(replyPort, encodeError("AI_DEBUG_FEED_PCM", "missing_pcm16"));
      return false;
    }

    const String resetText = trimCopy(getFieldOrEmpty(frame, "reset"));
    const bool resetSession = resetText == "1" || resetText == "true";
    const String quietText = trimCopy(getFieldOrEmpty(frame, "quiet"));
    const bool quiet = quietText == "1" || quietText == "true";

    std::vector<int16_t> samples;
    std::string decodeError;
    if (!decodePcm16LeHex(std::string(payload.c_str()), samples, &decodeError)) {
      writeProtocolLine(replyPort,
                        encodeError("AI_DEBUG_FEED_PCM",
                                    decodeError.empty() ? "decode_failed" : decodeError.c_str()));
      return false;
    }
    if (samples.empty()) {
      writeProtocolLine(replyPort, encodeError("AI_DEBUG_FEED_PCM", "empty_pcm16"));
      return false;
    }

    if (!requestVoiceDebugFeedPcm16(samples.data(), samples.size(), resetSession)) {
      writeProtocolLine(replyPort, encodeError("AI_DEBUG_FEED_PCM", "feed_failed"));
      return false;
    }

    if (!quiet) {
      writeProtocolLine(replyPort, encodeResponse("AI_DEBUG_FEED_PCM"));
      KeyValueField fields[] = {
          {"samples", String(samples.size())},
          {"reset", resetSession ? "1" : "0"},
      };
      broadcastProtocolLine(encodeEvent("AI_DEBUG_FEED_PCM", fields, 2));
    }
    return true;
  }

  if (frame.name == "AI_DEBUG_CLOUD") {
    const DoubaoDebugSnapshot debug = currentVoiceCloudDebugSnapshot();
    writeProtocolLine(replyPort, encodeResponse("AI_DEBUG_CLOUD"));
    KeyValueField fields[] = {
        {"open", debug.open ? "1" : "0"},
        {"connConfirmed", debug.connectionConfirmed ? "1" : "0"},
        {"sessionStarted", debug.sessionStarted ? "1" : "0"},
        {"sessionConfirmed", debug.sessionConfirmed ? "1" : "0"},
        {"asrEnded", debug.asrEnded ? "1" : "0"},
        {"audioBytes", String(debug.audioBytesSent)},
        {"pendingSamples", String(debug.pendingPlaybackSamples)},
        {"readOffset", String(debug.playbackReadOffset)},
        {"ttsBytes", String(debug.totalTtsPayloadBytes)},
        {"producedSamples", String(debug.totalPlaybackSamplesProduced)},
        {"ttsResponses", String(debug.ttsResponseCount)},
        {"lastEvent", String(debug.lastEventId)},
        {"playbackStarted", debug.playbackStartedPending ? "1" : "0"},
        {"playbackFinished", debug.playbackFinishedPending ? "1" : "0"},
        {"lastError", debug.lastError},
        {"lastFault", debug.lastTerminalError},
        {"lastAsr", debug.lastAsrText},
        {"lastTts", debug.lastTtsText},
        {"lastChat", debug.lastChatText},
        {"trace", debug.recentEventTrace},
    };
    broadcastProtocolLine(encodeEvent("AI_DEBUG_CLOUD", fields, 20));
    return true;
  }

  if (frame.name == "AI_DEBUG_TEXT") {
    const String text = trimCopy(getFieldOrEmpty(frame, "text", "content"));
    if (text.isEmpty()) {
      writeProtocolLine(replyPort, encodeError("AI_DEBUG_TEXT", "missing_text"));
      return false;
    }
    if (!requestVoiceDebugTextQuery(text.c_str())) {
      writeProtocolLine(replyPort, encodeError("AI_DEBUG_TEXT", "send_failed"));
      return false;
    }
    writeProtocolLine(replyPort, encodeResponse("AI_DEBUG_TEXT"));
    publishAiStateIfChanged(true);
    return true;
  }

  writeProtocolLine(replyPort, encodeError(frame.name, "unsupported"));
  return false;
}

bool refreshWeatherNow(String& message) {
  const RuntimeState state = snapshotState();
  if (!state.wifi.connected) {
    message = "weather_refresh_failed";
    return false;
  }

  WeatherState weather;
  if (!gWeatherService.fetch(state.city, weather)) {
    withStateLock([&]() {
      if (gState.weather.valid) {
        gState.weather.stale = true;
      }
    });
    message = "weather_refresh_failed";
    return false;
  }

  AppCommand command;
  command.type = AppCommandType::SetWeatherSnapshot;
  command.weather = weather;
  withStateLock([&]() { applyCommand(gState, command, millis()); });
  gLastWeatherFetchMs = millis();
  sendWeatherEvent(weather);
  sendStatusEvent();
  return true;
}

bool setCityFromApi(const String& cityInput, String& message) {
  if (cityInput.isEmpty()) {
    message = "missing_city";
    return false;
  }

  const String city = trimCopy(cityInput);
  if (city.isEmpty()) {
    message = "empty_city";
    return false;
  }

  const RuntimeState state = snapshotState();
  WeatherState weather;
  const bool shouldFetchWeather = state.wifi.connected;
  if (shouldFetchWeather && !gWeatherService.fetch(city, weather)) {
    message = "fetch_failed";
    return false;
  }

  if (!gStorage.saveCity(city)) {
    message = "save_failed";
    return false;
  }

  withStateLock([&]() {
    AppCommand cityCommand;
    cityCommand.type = AppCommandType::SetCity;
    cityCommand.city = city;
    applyCommand(gState, cityCommand, millis());

    if (shouldFetchWeather) {
      AppCommand weatherCommand;
      weatherCommand.type = AppCommandType::SetWeatherSnapshot;
      weatherCommand.weather = weather;
      applyCommand(gState, weatherCommand, millis());
      gLastWeatherFetchMs = millis();
    } else {
      gState.weather = WeatherState{};
      gLastWeatherFetchMs = 0;
    }
  });

  if (shouldFetchWeather) {
    sendWeatherEvent(weather);
  } else {
    sendWeatherEvent(WeatherState{});
  }
  sendCityEvent(snapshotState());
  sendStatusEvent();
  return true;
}

bool setSettingsFromApi(const String& weatherIntervalSec,
                        const String& deviceTimeoutSec,
                        const String& loadTempAlarm,
                        const String& loadPowerAlarm,
                        const String& psuVoltageAlarm,
                        const String& psuCurrentAlarm,
                        String& message) {
  uint32_t weatherIntervalSecValue = 0;
  uint32_t deviceTimeoutSecValue = 0;
  float loadTempAlarmValue = 0.0f;
  float loadPowerAlarmValue = 0.0f;
  float psuVoltageAlarmValue = 0.0f;
  float psuCurrentAlarmValue = 0.0f;

  if (!parseUnsignedLongStrict(weatherIntervalSec, weatherIntervalSecValue)) {
    message = "invalid_weather_interval";
    return false;
  }
  if (!parseUnsignedLongStrict(deviceTimeoutSec, deviceTimeoutSecValue)) {
    message = "invalid_device_timeout";
    return false;
  }
  if (!parseFloatStrict(loadTempAlarm, loadTempAlarmValue) || loadTempAlarmValue < kMinAlarmThreshold ||
      loadTempAlarmValue > kMaxLoadTempAlarm) {
    message = "invalid_load_temp_alarm";
    return false;
  }
  if (!parseFloatStrict(loadPowerAlarm, loadPowerAlarmValue) || loadPowerAlarmValue < kMinAlarmThreshold ||
      loadPowerAlarmValue > kMaxLoadPowerAlarm) {
    message = "invalid_load_power_alarm";
    return false;
  }
  if (!parseFloatStrict(psuVoltageAlarm, psuVoltageAlarmValue) || psuVoltageAlarmValue < kMinAlarmThreshold ||
      psuVoltageAlarmValue > kMaxPsuVoltageAlarm) {
    message = "invalid_psu_voltage_alarm";
    return false;
  }
  if (!parseFloatStrict(psuCurrentAlarm, psuCurrentAlarmValue) || psuCurrentAlarmValue < kMinAlarmThreshold ||
      psuCurrentAlarmValue > kMaxPsuCurrentAlarm) {
    message = "invalid_psu_current_alarm";
    return false;
  }

  const uint32_t weatherIntervalMs = weatherIntervalSecValue * 1000UL;
  const uint32_t deviceTimeoutMs = deviceTimeoutSecValue * 1000UL;
  if (weatherIntervalMs < kMinWeatherIntervalMs || weatherIntervalMs > kMaxWeatherIntervalMs) {
    message = "invalid_weather_interval";
    return false;
  }
  if (deviceTimeoutMs < kMinDeviceTimeoutMs || deviceTimeoutMs > kMaxDeviceTimeoutMs) {
    message = "invalid_device_timeout";
    return false;
  }

  const RuntimeState state = snapshotState();
  SettingsState nextSettings = state.settings;
  nextSettings.weatherIntervalMs = weatherIntervalMs;
  nextSettings.deviceTimeoutMs = deviceTimeoutMs;
  nextSettings.loadTempAlarm = loadTempAlarmValue;
  nextSettings.loadPowerAlarm = loadPowerAlarmValue;
  nextSettings.psuVoltageAlarm = psuVoltageAlarmValue;
  nextSettings.psuCurrentAlarm = psuCurrentAlarmValue;

  if (!gStorage.saveSettings(nextSettings)) {
    message = "settings_save_failed";
    return false;
  }

  AppCommand command;
  command.type = AppCommandType::SetSettings;
  command.settings = nextSettings;
  withStateLock([&]() { applyCommand(gState, command, millis()); });
  sendSettingsEvent(snapshotState());
  sendStatusEvent();
  return true;
}

bool setButtonFromApi(uint8_t index, bool state, String& message) {
  if (index < 1 || index > 3) {
    message = "invalid_button";
    return false;
  }

  AppCommand command;
  command.type = AppCommandType::SetButton;
  command.buttonIndex = index;
  command.buttonState = state;
  withStateLock([&]() { applyCommand(gState, command, millis()); });

  KeyValueField fields[] = {
      {"index", String(index)},
      {"state", state ? "1" : "0"},
  };
  broadcastProtocolLine(encodeEvent("BUTTON", fields, 2));
  sendStatusEvent();
  return true;
}

bool scanWifiFromApi(String& json, String& message) {
  const RuntimeState state = snapshotState();
  const int networkCount = gWiFiManager.scanNetworks();
  if (networkCount < 0) {
    message = "fetch_failed";
    return false;
  }

  json = "{\"ok\":true,\"networks\":[";
  bool first = true;
  for (int i = 0; i < networkCount; ++i) {
    const String ssid = WiFi.SSID(i);
    if (ssid.isEmpty()) {
      continue;
    }

    if (!first) {
      json += ",";
    }
    first = false;
    json += "{";
    json += "\"ssid\":\"";
    json += jsonEscape(ssid);
    json += "\"";
    json += ",\"rssi\":";
    json += String(WiFi.RSSI(i));
    json += ",\"encryption\":\"";
    json += jsonEscape(wifiEncryptionToText(WiFi.encryptionType(i)));
    json += "\"";
    json += ",\"saved\":";
    json += boolToJson(findProfileIndex(state.wifi.saved, state.wifi.savedCount, ssid) >= 0);
    json += "}";
  }
  WiFi.scanDelete();
  json += "]}";
  return true;
}

bool connectWifiFromApi(const String& ssidInput, const String& password, String& message) {
  const String ssid = trimCopy(ssidInput);
  if (ssid.isEmpty()) {
    message = "empty_ssid";
    return false;
  }

  WiFiProfile profile{ssid, password};
  if (!gWiFiManager.connectProfile(profile, kWiFiConnectTimeoutMs)) {
    withStateLock([&]() { refreshWiFiStateLocked(); });
    message = "connect_failed";
    return false;
  }

  const RuntimeState state = snapshotState();
  WiFiProfile profiles[kMaxSavedWiFi];
  uint8_t count = state.wifi.savedCount;
  for (uint8_t i = 0; i < count; ++i) {
    profiles[i] = state.wifi.saved[i];
  }
  upsertProfileToFront(profiles, count, ssid, password);

  if (!gStorage.saveWiFiProfiles(profiles, count)) {
    message = "save_failed";
    return false;
  }

  withStateLock([&]() {
    setSavedProfilesLocked(profiles, count);
    refreshWiFiStateLocked();
  });
  gLastWeatherFetchMs = 0;
  sendWiFiEvent(snapshotState());
  sendStatusEvent();
  return true;
}

bool selectWifiFromApi(const String& ssidInput, String& message) {
  const String ssid = trimCopy(ssidInput);
  if (ssid.isEmpty()) {
    message = "empty_ssid";
    return false;
  }

  const RuntimeState state = snapshotState();
  WiFiProfile profiles[kMaxSavedWiFi];
  uint8_t count = state.wifi.savedCount;
  for (uint8_t i = 0; i < count; ++i) {
    profiles[i] = state.wifi.saved[i];
  }

  const int profileIndex = findProfileIndex(profiles, count, ssid);
  if (profileIndex < 0) {
    message = "unknown_ssid";
    return false;
  }

  if (!gWiFiManager.connectProfile(profiles[profileIndex], kWiFiConnectTimeoutMs)) {
    withStateLock([&]() { refreshWiFiStateLocked(); });
    message = "connect_failed";
    return false;
  }

  moveProfileToFront(profiles, count, static_cast<uint8_t>(profileIndex));
  if (!gStorage.saveWiFiProfiles(profiles, count)) {
    message = "save_failed";
    return false;
  }

  withStateLock([&]() {
    setSavedProfilesLocked(profiles, count);
    refreshWiFiStateLocked();
  });
  gLastWeatherFetchMs = 0;
  sendWiFiEvent(snapshotState());
  sendStatusEvent();
  return true;
}

bool forgetWifiFromApi(const String& ssidInput, String& message) {
  const String ssid = trimCopy(ssidInput);
  if (ssid.isEmpty()) {
    message = "empty_ssid";
    return false;
  }

  const RuntimeState state = snapshotState();
  WiFiProfile profiles[kMaxSavedWiFi];
  uint8_t count = state.wifi.savedCount;
  for (uint8_t i = 0; i < count; ++i) {
    profiles[i] = state.wifi.saved[i];
  }

  const bool wasConnected = state.wifi.connected && state.wifi.ssid == ssid;
  if (!removeProfile(profiles, count, ssid)) {
    message = "unknown_ssid";
    return false;
  }

  if (!gStorage.saveWiFiProfiles(profiles, count)) {
    message = "save_failed";
    return false;
  }

  if (wasConnected) {
    WiFi.disconnect();
    delay(100);
  }

  withStateLock([&]() {
    setSavedProfilesLocked(profiles, count);
    refreshWiFiStateLocked();
  });
  sendWiFiEvent(snapshotState());
  sendStatusEvent();
  return true;
}

void startAppTask() {
  if (xTaskCreatePinnedToCore(appTaskMain, "AppTask", 8192, nullptr, 3, nullptr, 1) != pdPASS) {
    reportTaskCreateFailure("AppTask");
  }
}

void startNetTask() {
  if (xTaskCreatePinnedToCore(netTaskMain, "NetTask", 12288, nullptr, 2, nullptr, 0) != pdPASS) {
    reportTaskCreateFailure("NetTask");
  }
}

void startUartTask() {
  // UART command handling copies RuntimeState snapshots and can transiently use
  // more stack while servicing WiFi requests, so keep this task comfortably
  // above the default networking command path.
  if (xTaskCreatePinnedToCore(uartTaskMain, "UartTask", 16384, nullptr, 2, nullptr, 1) != pdPASS) {
    reportTaskCreateFailure("UartTask");
  }
}

}  // namespace app
