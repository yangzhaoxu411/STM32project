#include "web_server.h"

#include <ctype.h>

#include "app_config.h"
#include "app_task.h"
#include "web_page.h"

namespace app {

namespace {

String trimCopy(const String& value) {
  String trimmed = value;
  trimmed.trim();
  return trimmed;
}

bool isClientErrorMessage(const String& message) {
  return message == "missing_city" || message == "empty_city" || message == "missing_ssid" ||
         message == "empty_ssid" || message == "unknown_ssid" || message == "missing_button_args" ||
         message == "invalid_button" || message == "missing_settings" ||
         message == "invalid_weather_interval" || message == "invalid_device_timeout" ||
         message == "invalid_load_temp_alarm" || message == "invalid_load_power_alarm" ||
         message == "invalid_psu_voltage_alarm" || message == "invalid_psu_current_alarm";
}

int statusCodeForMessage(const String& message) {
  if (message == "not_found") {
    return 404;
  }
  return isClientErrorMessage(message) ? 400 : 503;
}

bool extractJsonField(const String& body, const char* key, String& value) {
  const String quotedKey = "\"" + String(key) + "\"";
  const int keyPos = body.indexOf(quotedKey);
  if (keyPos < 0) {
    return false;
  }

  const int colonPos = body.indexOf(':', keyPos + quotedKey.length());
  if (colonPos < 0) {
    return false;
  }

  int valuePos = colonPos + 1;
  while (valuePos < static_cast<int>(body.length()) && isspace(static_cast<unsigned char>(body[valuePos]))) {
    ++valuePos;
  }
  if (valuePos >= static_cast<int>(body.length())) {
    return false;
  }

  if (body[valuePos] != '"') {
    int endPos = valuePos;
    while (endPos < static_cast<int>(body.length()) && body[endPos] != ',' && body[endPos] != '}') {
      ++endPos;
    }
    value = trimCopy(body.substring(valuePos, endPos));
    return true;
  }

  String parsed;
  bool escaped = false;
  for (int i = valuePos + 1; i < static_cast<int>(body.length()); ++i) {
    const char ch = body[i];
    if (escaped) {
      switch (ch) {
        case '"':
        case '\\':
        case '/':
          parsed += ch;
          break;
        case 'b':
          parsed += '\b';
          break;
        case 'f':
          parsed += '\f';
          break;
        case 'n':
          parsed += '\n';
          break;
        case 'r':
          parsed += '\r';
          break;
        case 't':
          parsed += '\t';
          break;
        case 'u':
          parsed += '?';
          i += 4;
          break;
        default:
          parsed += ch;
          break;
      }
      escaped = false;
      continue;
    }

    if (ch == '\\') {
      escaped = true;
      continue;
    }

    if (ch == '"') {
      value = parsed;
      return true;
    }

    parsed += ch;
  }

  return false;
}

bool parseButtonState(const String& value, bool& state) {
  const String normalized = trimCopy(value);
  if (normalized == "1" || normalized.equalsIgnoreCase("true") || normalized.equalsIgnoreCase("on")) {
    state = true;
    return true;
  }
  if (normalized == "0" || normalized.equalsIgnoreCase("false") || normalized.equalsIgnoreCase("off")) {
    state = false;
    return true;
  }
  return false;
}

}  // namespace

WebServerService::WebServerService() : server_(kHttpPort), pushServer_(kPushPort) {}

void WebServerService::begin() {
  setupRoutes();
  server_.begin();
  pushServer_.begin();
  pushServer_.setNoDelay(true);
}

void WebServerService::setupRoutes() {
  server_.on("/", HTTP_GET, [this]() { handleRoot(); });
  server_.on("/api/status", HTTP_GET, [this]() { handleStatus(); });
  server_.on("/api/weather/refresh", HTTP_POST, [this]() { handleRefreshWeather(); });
  server_.on("/api/city", HTTP_POST, [this]() { handleSetCity(); });
  server_.on("/api/settings", HTTP_POST, [this]() { handleSetSettings(); });
  server_.on("/api/wifi/scan", HTTP_GET, [this]() { handleScanWiFi(); });
  server_.on("/api/wifi/connect", HTTP_POST, [this]() { handleConnectWiFi(); });
  server_.on("/api/wifi/select", HTTP_POST, [this]() { handleSelectWiFi(); });
  server_.on("/api/wifi/forget", HTTP_POST, [this]() { handleForgetWiFi(); });
  server_.on("/api/button", HTTP_POST, [this]() { handleButton(); });
  server_.onNotFound([this]() { handleNotFound(); });
}

void WebServerService::handleRoot() {
  server_.send_P(200, "text/html; charset=utf-8", kWebPage);
}

void WebServerService::handleStatus() {
  const String json = currentStatusJson(pushConnected());
  lastSnapshot_ = json;
  sendJsonResponse(200, json);
}

void WebServerService::handleRefreshWeather() {
  String message;
  if (!refreshWeatherNow(message)) {
    sendJsonError(statusCodeForMessage(message), message);
    return;
  }

  handleStatus();
}

void WebServerService::handleSetCity() {
  String city;
  if (!extractJsonField(server_.arg("plain"), "city", city)) {
    sendJsonError(400, "missing_city");
    return;
  }

  String message;
  if (!setCityFromApi(city, message)) {
    sendJsonError(statusCodeForMessage(message), message);
    return;
  }

  handleStatus();
}

void WebServerService::handleSetSettings() {
  const String body = server_.arg("plain");
  String weatherIntervalSec;
  String deviceTimeoutSec;
  String loadTempAlarm;
  String loadPowerAlarm;
  String psuVoltageAlarm;
  String psuCurrentAlarm;

  if (!extractJsonField(body, "weatherIntervalSec", weatherIntervalSec) ||
      !extractJsonField(body, "deviceTimeoutSec", deviceTimeoutSec) ||
      !extractJsonField(body, "loadTempAlarm", loadTempAlarm) ||
      !extractJsonField(body, "loadPowerAlarm", loadPowerAlarm) ||
      !extractJsonField(body, "psuVoltageAlarm", psuVoltageAlarm) ||
      !extractJsonField(body, "psuCurrentAlarm", psuCurrentAlarm)) {
    sendJsonError(400, "missing_settings");
    return;
  }

  String message;
  if (!setSettingsFromApi(weatherIntervalSec,
                          deviceTimeoutSec,
                          loadTempAlarm,
                          loadPowerAlarm,
                          psuVoltageAlarm,
                          psuCurrentAlarm,
                          message)) {
    sendJsonError(statusCodeForMessage(message), message);
    return;
  }

  handleStatus();
}

void WebServerService::handleScanWiFi() {
  String json;
  String message;
  if (!scanWifiFromApi(json, message)) {
    sendJsonError(statusCodeForMessage(message), message);
    return;
  }

  sendJsonResponse(200, json);
}

void WebServerService::handleConnectWiFi() {
  const String body = server_.arg("plain");
  String ssid;
  String password;
  if (!extractJsonField(body, "ssid", ssid)) {
    sendJsonError(400, "missing_ssid");
    return;
  }
  extractJsonField(body, "password", password);

  String message;
  if (!connectWifiFromApi(ssid, password, message)) {
    sendJsonError(statusCodeForMessage(message), message);
    return;
  }

  handleStatus();
}

void WebServerService::handleSelectWiFi() {
  String ssid;
  if (!extractJsonField(server_.arg("plain"), "ssid", ssid)) {
    sendJsonError(400, "missing_ssid");
    return;
  }

  String message;
  if (!selectWifiFromApi(ssid, message)) {
    sendJsonError(statusCodeForMessage(message), message);
    return;
  }

  handleStatus();
}

void WebServerService::handleForgetWiFi() {
  String ssid;
  if (!extractJsonField(server_.arg("plain"), "ssid", ssid)) {
    sendJsonError(400, "missing_ssid");
    return;
  }

  String message;
  if (!forgetWifiFromApi(ssid, message)) {
    sendJsonError(statusCodeForMessage(message), message);
    return;
  }

  handleStatus();
}

void WebServerService::handleButton() {
  const String body = server_.arg("plain");
  String indexText;
  String stateText;
  if (!extractJsonField(body, "index", indexText) || !extractJsonField(body, "state", stateText)) {
    sendJsonError(400, "missing_button_args");
    return;
  }

  bool state = false;
  if (!parseButtonState(stateText, state)) {
    sendJsonError(400, "missing_button_args");
    return;
  }

  String message;
  if (!setButtonFromApi(static_cast<uint8_t>(trimCopy(indexText).toInt()), state, message)) {
    sendJsonError(statusCodeForMessage(message), message);
    return;
  }

  handleStatus();
}

void WebServerService::handleNotFound() {
  if (server_.uri() == "/favicon.ico") {
    server_.send(204, "text/plain", "");
    return;
  }

  if (server_.uri().startsWith("/api/")) {
    sendJsonError(404, "not_found");
    return;
  }

  server_.send(404, "text/plain; charset=utf-8", "404");
}

void WebServerService::sendJsonResponse(int statusCode, const String& json) {
  server_.send(statusCode, "application/json; charset=utf-8", json);
}

void WebServerService::sendJsonError(int statusCode, const String& message) {
  sendJsonResponse(statusCode, "{\"ok\":false,\"message\":\"" + message + "\"}");
}

void WebServerService::handleClient() {
  server_.handleClient();

  WiFiClient candidate = pushServer_.available();
  if (candidate) {
    pushClient_ = candidate;
    pushClient_.print("HTTP/1.1 200 OK\r\n");
    pushClient_.print("Content-Type: text/event-stream\r\n");
    pushClient_.print("Cache-Control: no-cache\r\n");
    pushClient_.print("Connection: keep-alive\r\n\r\n");
  }
}

void WebServerService::pushStatus(const String& snapshot) {
  if (snapshot.isEmpty()) {
    return;
  }

  const bool changed = snapshot != lastSnapshot_;
  lastSnapshot_ = snapshot;
  if (!changed) {
    return;
  }
  if (!pushClient_ || !pushClient_.connected()) {
    return;
  }

  pushClient_.print("event: status\n");
  pushClient_.print("data: ");
  pushClient_.print(snapshot);
  pushClient_.print("\n\n");
}

bool WebServerService::pushConnected() {
  return pushClient_ && pushClient_.connected();
}

}  // namespace app
