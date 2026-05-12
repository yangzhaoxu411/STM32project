#pragma once

#include <WebServer.h>
#include <WiFi.h>

#include "app_types.h"

namespace app {

class WebServerService {
 public:
  WebServerService();

  void begin();
  void handleClient();
  void pushStatus(const String& snapshot);
  bool pushConnected();

  WebServer& server() { return server_; }

 private:
  WebServer server_;
  WiFiServer pushServer_;
  WiFiClient pushClient_;
  String lastSnapshot_;

  void setupRoutes();
  void handleRoot();
  void handleStatus();
  void handleRefreshWeather();
  void handleSetCity();
  void handleSetSettings();
  void handleScanWiFi();
  void handleConnectWiFi();
  void handleSelectWiFi();
  void handleForgetWiFi();
  void handleButton();
  void handleNotFound();
  void sendJsonResponse(int statusCode, const String& json);
  void sendJsonError(int statusCode, const String& message);
};

}  // namespace app
