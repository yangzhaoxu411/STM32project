#pragma once

#include <WiFi.h>

#include "app_types.h"

namespace app {

void moveProfileToFront(WiFiProfile* profiles, uint8_t count, uint8_t index);
void upsertProfileToFront(WiFiProfile* profiles, uint8_t& count, const String& ssid, const String& password);
bool removeProfile(WiFiProfile* profiles, uint8_t& count, const String& ssid);
int findProfileIndex(const WiFiProfile* profiles, uint8_t count, const String& ssid);

class WiFiManagerService {
 public:
  void begin();
  bool connectProfile(const WiFiProfile& profile, uint32_t timeoutMs);
  bool connectAnySavedProfile(WiFiProfile* profiles, uint8_t count, uint32_t timeoutMs);
  int scanNetworks();
};

}  // namespace app
