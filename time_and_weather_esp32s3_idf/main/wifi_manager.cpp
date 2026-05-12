#include "wifi_manager.h"

namespace app {

void moveProfileToFront(WiFiProfile* profiles, uint8_t count, uint8_t index) {
  if (index >= count || index == 0) {
    return;
  }

  const WiFiProfile selected = profiles[index];
  for (int i = index; i > 0; --i) {
    profiles[i] = profiles[i - 1];
  }
  profiles[0] = selected;
}

int findProfileIndex(const WiFiProfile* profiles, uint8_t count, const String& ssid) {
  for (uint8_t i = 0; i < count; ++i) {
    if (profiles[i].ssid == ssid) {
      return i;
    }
  }
  return -1;
}

void upsertProfileToFront(WiFiProfile* profiles, uint8_t& count, const String& ssid, const String& password) {
  const int existing = findProfileIndex(profiles, count, ssid);
  const WiFiProfile profile{ssid, password};
  if (existing >= 0) {
    for (int i = existing; i > 0; --i) {
      profiles[i] = profiles[i - 1];
    }
    profiles[0] = profile;
    return;
  }

  uint8_t insertAt = 0;
  if (count < kMaxSavedWiFi) {
    insertAt = count++;
  } else {
    insertAt = kMaxSavedWiFi - 1;
  }

  for (int i = insertAt; i > 0; --i) {
    profiles[i] = profiles[i - 1];
  }
  profiles[0] = profile;
}

bool removeProfile(WiFiProfile* profiles, uint8_t& count, const String& ssid) {
  const int index = findProfileIndex(profiles, count, ssid);
  if (index < 0) {
    return false;
  }

  for (int i = index; i < count - 1; ++i) {
    profiles[i] = profiles[i + 1];
  }
  if (count > 0) {
    --count;
  }
  return true;
}

void WiFiManagerService::begin() {
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.persistent(false);
}

bool WiFiManagerService::connectProfile(const WiFiProfile& profile, uint32_t timeoutMs) {
  WiFi.disconnect(true, true);
  delay(200);
  if (profile.password.isEmpty()) {
    WiFi.begin(profile.ssid.c_str());
  } else {
    WiFi.begin(profile.ssid.c_str(), profile.password.c_str());
  }

  const uint32_t start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < timeoutMs) {
    delay(100);
  }
  return WiFi.status() == WL_CONNECTED;
}

bool WiFiManagerService::connectAnySavedProfile(WiFiProfile* profiles, uint8_t count, uint32_t timeoutMs) {
  for (uint8_t i = 0; i < count; ++i) {
    if (connectProfile(profiles[i], timeoutMs)) {
      moveProfileToFront(profiles, count, i);
      return true;
    }
  }
  return false;
}

int WiFiManagerService::scanNetworks() {
  return WiFi.scanNetworks();
}

}  // namespace app
