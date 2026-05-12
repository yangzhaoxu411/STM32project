#pragma once

#include <Arduino.h>
#include <HTTPClient.h>
#include <WiFi.h>

#include "app_types.h"

namespace app {

bool parseWeatherPayload(const String& nowPayload, const String& suggestionPayload, WeatherState& out);

class WeatherService {
 public:
  explicit WeatherService(const String& apiKey) : apiKey_(apiKey) {}

  bool fetch(const String& city, WeatherState& out);

 private:
  String apiKey_;

  bool httpGet(const String& url, String& payload);
};

}  // namespace app
