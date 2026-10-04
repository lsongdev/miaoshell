#include "Wifi.h"
#include "WifiSettings.h"
#include <WiFi.h>
#include <Preferences.h>
#if __has_include(<WifiConfig.h>)
#include <WifiConfig.h>
#else
#include <WifiConfig.example.h>
#endif
namespace hal { namespace wifi {
namespace {
Network networks[24];
size_t size = 0;
bool scanningNow = false, failedScan = false, autoConnect = false;
State connection = State::Disconnected;
uint32_t started = 0, retryAt = 0;
Settings settings;
void startConnection() {
  WiFi.disconnect();
  started = millis();
  connection = State::Connecting;
  WiFi.begin(settings.ssid, settings.password);
}
}
void begin() {
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(false); // The HAL owns retry timing, independent of UI pages.
  Preferences prefs;
  if (prefs.begin("wifi", false)) {
    if (prefs.isKey("network") && prefs.getBytesLength("network") == sizeof(settings)) {
      prefs.getBytes("network", &settings, sizeof(settings));
    } else if (prefs.isKey("ssid")) {
      prefs.getString("ssid").toCharArray(settings.ssid, sizeof(settings.ssid));
      if (prefs.isKey("password"))
        prefs.getString("password").toCharArray(settings.password, sizeof(settings.password));
      if (settings.valid()) prefs.putBytes("network", &settings, sizeof(settings));
    }
    prefs.end();
  }
  if (settings.valid()) { autoConnect = true; startConnection(); }
  else if (XIAOMIAO_WIFI_SSID[0]) configure(XIAOMIAO_WIFI_SSID, XIAOMIAO_WIFI_PASSWORD);
}

bool scan() {
  if (scanningNow) return false;
  if (connection == State::Connecting) {
    WiFi.disconnect();
    connection = State::Failed;
    retryAt = millis() + 10000;
  }
  WiFi.scanDelete();
  failedScan = false;
  const int result = WiFi.scanNetworks(true);
  scanningNow = result == WIFI_SCAN_RUNNING;
  failedScan = result == WIFI_SCAN_FAILED;
  return !failedScan;
}
void update(uint32_t now) {
  if (scanningNow) {
    const int result = WiFi.scanComplete();
    if (result != WIFI_SCAN_RUNNING) {
      scanningNow = false;
      failedScan = result < 0;
      if (result >= 0) {
        size = 0;
        // Deduplicate SSIDs and keep the strongest 24, independent of driver order.
        for (int i = 0; i < result; ++i) {
          const String name = WiFi.SSID(i);
          if (!name.length()) continue;
          size_t slot = size;
          for (size_t j = 0; j < size; ++j) if (networks[j].ssid == name) { slot = j; break; }
          const int signal = WiFi.RSSI(i);
          if (slot < size && signal <= networks[slot].rssi) continue;
          if (slot == size) {
            if (size < 24) ++size;
            else { slot = size - 1; if (signal <= networks[slot].rssi) continue; }
          }
          const auto auth = WiFi.encryptionType(i);
          const bool personal = auth == WIFI_AUTH_OPEN || auth == WIFI_AUTH_WPA_PSK ||
                                auth == WIFI_AUTH_WPA2_PSK || auth == WIFI_AUTH_WPA_WPA2_PSK ||
                                auth == WIFI_AUTH_WPA3_PSK || auth == WIFI_AUTH_WPA2_WPA3_PSK;
          networks[slot] = {name, signal, auth != WIFI_AUTH_OPEN, personal};
          while (slot && networks[slot].rssi > networks[slot - 1].rssi) {
            const Network previous = networks[slot - 1];
            networks[slot - 1] = networks[slot]; networks[slot] = previous; --slot;
          }
        }
      }
      WiFi.scanDelete();
    }
  }
  if (WiFi.isConnected()) connection = State::Connected;
  else {
    if (connection == State::Connected) {
      if (autoConnect) startConnection();
      else connection = State::Disconnected;
    }
    if (connection == State::Connecting && static_cast<int32_t>(now - started) >= 15000) {
      WiFi.disconnect();
      connection = State::Failed;
      retryAt = now + 10000;
    }
    if (connection == State::Failed && autoConnect && !scanningNow &&
        static_cast<int32_t>(now - retryAt) >= 0) startConnection();
  }
}
ConfigureResult configure(const String &name, const String &password) {
  if (scanningNow) return ConfigureResult::Busy;
  if (name.isEmpty() || name.length() > 32 || password.length() > 63) return ConfigureResult::Invalid;
  Settings candidate;
  name.toCharArray(candidate.ssid, sizeof(candidate.ssid));
  password.toCharArray(candidate.password, sizeof(candidate.password));
  Preferences prefs;
  if (!prefs.begin("wifi", false)) return ConfigureResult::SaveFailed;
  // One blob commits SSID and password together, including configurations made offline.
  const bool saved = prefs.putBytes("network", &candidate, sizeof(candidate)) == sizeof(candidate);
  prefs.end();
  if (!saved) return ConfigureResult::SaveFailed;
  settings = candidate;
  autoConnect = true;
  startConnection();
  return ConfigureResult::Started;
}
String configuredSsid() { return settings.valid() ? String(settings.ssid) : String(); }
void disconnect() {
  autoConnect = false;
  WiFi.disconnect(); connection = State::Disconnected;
}

bool scanning() { return scanningNow; }
bool scanFailed() { return failedScan; }
size_t count() { return size; }
const Network &network(size_t index) { return networks[index]; }
State state() { return connection; }
bool connected() { return WiFi.isConnected(); }
String ssid() { return WiFi.SSID(); }
String ip() { return WiFi.localIP().toString(); }
int rssi() { return connected() ? WiFi.RSSI() : -127; }
}}
