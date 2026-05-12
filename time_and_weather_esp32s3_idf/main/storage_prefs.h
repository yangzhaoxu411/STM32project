#pragma once

#include <Preferences.h>

#include "app_types.h"

namespace app {

// Internal NVS keys are shortened to satisfy the 15-character Preferences/NVS
// key limit while preserving the logical settings names used by the app.
constexpr char kSysKeyCity[] = "city";
constexpr char kSysKeyWeatherInterval[] = "weather_int";
constexpr char kSysKeyDeviceTimeout[] = "device_to";
constexpr char kSysKeyLoadTempAlarm[] = "load_temp_al";
constexpr char kSysKeyLoadPowerAlarm[] = "load_power_al";
constexpr char kSysKeyPsuVoltageAlarm[] = "psu_volt_al";
constexpr char kSysKeyPsuCurrentAlarm[] = "psu_curr_al";
constexpr char kWifiKeyActiveBank[] = "act_bank";

inline const char* wifiBankPrefix(uint8_t bank) {
  return bank == 0 ? "b0_" : "b1_";
}

inline String wifiBankKey(uint8_t bank, const char* suffix) {
  return String(wifiBankPrefix(bank)) + suffix;
}

template <typename SysPrefsT, typename WiFiPrefsT>
bool beginStoragePrefs(SysPrefsT& sysPrefs, WiFiPrefsT& wifiPrefs) {
  if (!sysPrefs.begin("sys", false)) {
    return false;
  }
  if (!wifiPrefs.begin("wifi", false)) {
    sysPrefs.end();
    return false;
  }
  return true;
}

template <typename PrefsT>
bool saveCityToPrefs(PrefsT& sysPrefs, const String& city) {
  const size_t written = sysPrefs.putString(kSysKeyCity, city);
  if (written > 0) {
    return true;
  }
  return sysPrefs.getString(kSysKeyCity, String("__missing__")) == city;
}

template <typename PrefsT>
bool saveWiFiProfilesToPrefs(PrefsT& wifiPrefs, const WiFiProfile* profiles, uint8_t count) {
  const uint8_t activeBank = static_cast<uint8_t>(wifiPrefs.getUChar(kWifiKeyActiveBank, 0) & 0x01U);
  const uint8_t inactiveBank = static_cast<uint8_t>(activeBank ^ 0x01U);
  const uint8_t boundedCount = count > kMaxSavedWiFi ? kMaxSavedWiFi : count;
  const uint8_t activePreviousCount =
      static_cast<uint8_t>(wifiPrefs.getUChar(wifiBankKey(activeBank, "count").c_str(), 0));
  const uint8_t inactivePreviousCount =
      static_cast<uint8_t>(wifiPrefs.getUChar(wifiBankKey(inactiveBank, "count").c_str(), 0));
  bool ok = true;

  for (uint8_t i = 0; i < boundedCount; ++i) {
    const String index = String(i);
    const String ssidKey = wifiBankKey(inactiveBank, ("ssid_" + index).c_str());
    const String pwdKey = wifiBankKey(inactiveBank, ("pwd_" + index).c_str());
    ok &= wifiPrefs.putString(ssidKey.c_str(), profiles[i].ssid) > 0;
    if (profiles[i].password.isEmpty()) {
      ok &= wifiPrefs.remove(pwdKey.c_str()) || !wifiPrefs.isKey(pwdKey.c_str());
    } else {
      ok &= wifiPrefs.putString(pwdKey.c_str(), profiles[i].password) > 0;
    }
  }

  if (!ok) {
    return false;
  }

  if (wifiPrefs.putUChar(wifiBankKey(inactiveBank, "count").c_str(), boundedCount) == 0) {
    return false;
  }

  if (wifiPrefs.putUChar(kWifiKeyActiveBank, inactiveBank) == 0) {
    return false;
  }

  for (uint8_t i = boundedCount; i < inactivePreviousCount && i < kMaxSavedWiFi; ++i) {
    const String index = String(i);
    const String ssidKey = wifiBankKey(inactiveBank, ("ssid_" + index).c_str());
    const String pwdKey = wifiBankKey(inactiveBank, ("pwd_" + index).c_str());
    wifiPrefs.remove(ssidKey.c_str());
    wifiPrefs.remove(pwdKey.c_str());
  }

  for (uint8_t i = boundedCount; i < activePreviousCount && i < kMaxSavedWiFi; ++i) {
    const String index = String(i);
    const String ssidKey = wifiBankKey(activeBank, ("ssid_" + index).c_str());
    const String pwdKey = wifiBankKey(activeBank, ("pwd_" + index).c_str());
    wifiPrefs.remove(ssidKey.c_str());
    wifiPrefs.remove(pwdKey.c_str());
  }

  if (boundedCount < activePreviousCount) {
    wifiPrefs.putUChar(wifiBankKey(activeBank, "count").c_str(), boundedCount);
  }

  return true;
}

template <typename PrefsT>
bool loadWiFiProfilesFromPrefs(PrefsT& wifiPrefs, WiFiProfile* profiles, uint8_t& count) {
  const uint8_t activeBank = static_cast<uint8_t>(wifiPrefs.getUChar(kWifiKeyActiveBank, 0) & 0x01U);
  const uint8_t boundedCount =
      static_cast<uint8_t>(wifiPrefs.getUChar(wifiBankKey(activeBank, "count").c_str(), 0));
  count = boundedCount > kMaxSavedWiFi ? kMaxSavedWiFi : boundedCount;
  for (uint8_t i = 0; i < count; ++i) {
    const String index = String(i);
    profiles[i].ssid = wifiPrefs.getString(wifiBankKey(activeBank, ("ssid_" + index).c_str()).c_str(), "");
    profiles[i].password = wifiPrefs.getString(wifiBankKey(activeBank, ("pwd_" + index).c_str()).c_str(), "");
  }
  return true;
}

class StoragePrefs {
 public:
  bool begin();
  void load(RuntimeState& state);
  bool saveCity(const String& city);
  bool saveSettings(const SettingsState& settings);
  bool saveWiFiProfiles(const WiFiProfile* profiles, uint8_t count);

 private:
  Preferences sysPrefs_;
  Preferences wifiPrefs_;
};

}  // namespace app
