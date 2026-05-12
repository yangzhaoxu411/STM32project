#include "storage_prefs.h"

namespace app {

bool StoragePrefs::begin() {
  return beginStoragePrefs(sysPrefs_, wifiPrefs_);
}

void StoragePrefs::load(RuntimeState& state) {
  state.city = sysPrefs_.getString(kSysKeyCity, kDefaultCity);
  state.settings.weatherIntervalMs =
      sysPrefs_.getULong(kSysKeyWeatherInterval, kDefaultWeatherIntervalMs / 1000UL) * 1000UL;
  state.settings.deviceTimeoutMs =
      sysPrefs_.getULong(kSysKeyDeviceTimeout, kDefaultDeviceTimeoutMs / 1000UL) * 1000UL;
  state.settings.loadTempAlarm = sysPrefs_.getFloat(kSysKeyLoadTempAlarm, 65.0f);
  state.settings.loadPowerAlarm = sysPrefs_.getFloat(kSysKeyLoadPowerAlarm, 120.0f);
  state.settings.psuVoltageAlarm = sysPrefs_.getFloat(kSysKeyPsuVoltageAlarm, 24.0f);
  state.settings.psuCurrentAlarm = sysPrefs_.getFloat(kSysKeyPsuCurrentAlarm, 5.0f);

  loadWiFiProfilesFromPrefs(wifiPrefs_, state.wifi.saved, state.wifi.savedCount);
}

bool StoragePrefs::saveCity(const String& city) {
  return saveCityToPrefs(sysPrefs_, city);
}

bool StoragePrefs::saveSettings(const SettingsState& settings) {
  bool ok = true;
  ok &= sysPrefs_.putULong(kSysKeyWeatherInterval, settings.weatherIntervalMs / 1000UL) > 0;
  ok &= sysPrefs_.putULong(kSysKeyDeviceTimeout, settings.deviceTimeoutMs / 1000UL) > 0;
  ok &= sysPrefs_.putFloat(kSysKeyLoadTempAlarm, settings.loadTempAlarm) > 0;
  ok &= sysPrefs_.putFloat(kSysKeyLoadPowerAlarm, settings.loadPowerAlarm) > 0;
  ok &= sysPrefs_.putFloat(kSysKeyPsuVoltageAlarm, settings.psuVoltageAlarm) > 0;
  ok &= sysPrefs_.putFloat(kSysKeyPsuCurrentAlarm, settings.psuCurrentAlarm) > 0;
  return ok;
}

bool StoragePrefs::saveWiFiProfiles(const WiFiProfile* profiles, uint8_t count) {
  return saveWiFiProfilesToPrefs(wifiPrefs_, profiles, count);
}

}  // namespace app
