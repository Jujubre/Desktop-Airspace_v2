#include "network/WifiSetup.h"

#include <WiFi.h>

namespace micro_radar {

void WifiSetup::begin(const String& ssid, const String& password) {
  ssid_ = ssid;
  password_ = password;
  WiFi.persistent(false);
  WiFi.mode(WIFI_OFF);
  delay(150);
  retrySavedNetwork();
  WiFi.setSleep(false);
}

void WifiSetup::startAccessPoint() {
  lastApAttemptMs_ = millis();
  apReady_ = WiFi.softAP(kSsid);
  Serial.printf("Setup AP %s: %s, IP: %s\n", kSsid, apReady_ ? "started" : "failed", WiFi.softAPIP().toString().c_str());
}

void WifiSetup::startSetup() {
  wasConnected_ = connectedEvent_ = false;
  setupActive_ = true;
  menuRequested_ = true;
  // Stop failed station scans/reconnects so the setup hotspot stays reachable.
  // Keep credentials in the app config; this is not a factory reset.
  WiFi.setAutoReconnect(false);
  WiFi.disconnect(false, false);
  WiFi.mode(WIFI_AP);
  startAccessPoint();
}

void WifiSetup::retrySavedNetwork() {
  if (ssid_.isEmpty()) {
    startSetup();
    return;
  }
  setupActive_ = false;
  menuRequested_ = true;
  wasConnected_ = connectedEvent_ = false;
  WiFi.setAutoReconnect(false);
  WiFi.disconnect(false, false);
  WiFi.mode(WIFI_AP_STA);
  startAccessPoint();
  lastConnectedMs_ = lastReconnectMs_ = millis();
  WiFi.setAutoReconnect(true);
  WiFi.begin(ssid_.c_str(), password_.c_str());
  Serial.println("Wi-Fi station starting: " + ssid_);
}

void WifiSetup::updateCredentials(const String& ssid, const String& password) {
  if (ssid_ == ssid && password_ == password) return;
  ssid_ = ssid;
  password_ = password;
  retrySavedNetwork();
}

void WifiSetup::tick(uint32_t now) {
  if (!apReady_ && now - lastApAttemptMs_ >= 5000) startAccessPoint();
  if (setupActive_) return;
  if (WiFi.status() == WL_CONNECTED) {
    if (!wasConnected_) {
      connectedEvent_ = true;
      Serial.printf("Wi-Fi connected: IP=%s\n", WiFi.localIP().toString().c_str());
    }
    wasConnected_ = true;
    lastConnectedMs_ = now;
    return;
  }
  wasConnected_ = false;
  if (now - lastConnectedMs_ >= 30000) {
    startSetup();
    return;
  }
  const uint32_t retryMs = WiFi.status() == WL_NO_SSID_AVAIL ? 30000 : 15000;
  if (now - lastReconnectMs_ >= retryMs) {
    lastReconnectMs_ = now;
    WiFi.reconnect();
  }
}

bool WifiSetup::takeMenuRequest() {
  const bool requested = menuRequested_;
  menuRequested_ = false;
  return requested;
}

bool WifiSetup::takeConnectedEvent() {
  const bool connected = connectedEvent_;
  connectedEvent_ = false;
  return connected;
}

}  // namespace micro_radar
