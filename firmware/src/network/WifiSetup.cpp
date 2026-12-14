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
  if (!setupActive_) return;
  lastApAttemptMs_ = millis();
  apReady_ = WiFi.softAP(kSsid);
  Serial.printf("Setup AP %s: %s, IP: %s\n", kSsid, apReady_ ? "started" : "failed", WiFi.softAPIP().toString().c_str());
}

void WifiSetup::startSetup() {
  wasConnected_ = connectedEvent_ = false;
  setupActive_ = true;
  menuRequested_ = true;
  stationAttemptActive_ = false;
  offlineMenuShown_ = false;
  setupStartedMs_ = millis();
  // Stop failed station scans/reconnects so the setup hotspot stays reachable.
  // Keep credentials in the app config; this is not a factory reset.
  WiFi.setAutoReconnect(false);
  WiFi.disconnect(false, false);
  WiFi.mode(WIFI_AP);
  startAccessPoint();
}

void WifiSetup::closeAccessPoint() {
  setupActive_ = apReady_ = false;
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  Serial.println("Setup AP closed");
}

void WifiSetup::stopSetup() {
  closeAccessPoint();
  if (!stationAttemptActive_ && hasSavedNetwork()) retrySavedNetwork();
}

uint16_t WifiSetup::secondsRemaining(uint32_t now) const {
  const uint32_t elapsed = now - setupStartedMs_;
  return setupActive_ && elapsed < kSetupDurationMs ? (kSetupDurationMs - elapsed + 999) / 1000 : 0;
}

void WifiSetup::retrySavedNetwork() {
  menuRequested_ = true;
  wasConnected_ = connectedEvent_ = false;
  stationAttemptActive_ = hasSavedNetwork();
  offlineMenuShown_ = false;
  WiFi.setAutoReconnect(false);
  WiFi.disconnect(false, false);
  // Only a physical Start action may open an AP. A phone may retain its
  // existing setup session while new credentials are being tried.
  WiFi.mode(setupActive_ ? (stationAttemptActive_ ? WIFI_AP_STA : WIFI_AP) : WIFI_STA);
  if (setupActive_ && !apReady_) startAccessPoint();
  lastConnectedMs_ = lastReconnectMs_ = millis();
  if (!stationAttemptActive_) return;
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
  if (setupActive_ && now - setupStartedMs_ >= kSetupDurationMs) {
    Serial.println("Setup AP: five-minute limit reached");
    stopSetup();
    // Restarting station mode may advance millis(); use a fresh tick before
    // evaluating connection timers against the new attempt timestamps.
    return;
  }
  if (setupActive_ && !apReady_ && now - lastApAttemptMs_ >= 5000) startAccessPoint();
  if (WiFi.status() == WL_CONNECTED) {
    if (setupActive_) closeAccessPoint();
    if (!wasConnected_) {
      connectedEvent_ = true;
      Serial.printf("Wi-Fi connected: IP=%s\n", WiFi.localIP().toString().c_str());
    }
    wasConnected_ = true;
    lastConnectedMs_ = now;
    offlineMenuShown_ = false;
    return;
  }
  wasConnected_ = false;
  if (stationAttemptActive_ && !offlineMenuShown_ && now - lastConnectedMs_ >= 30000) {
    menuRequested_ = offlineMenuShown_ = true;
  }
  const uint32_t retryMs = WiFi.status() == WL_NO_SSID_AVAIL ? 30000 : 15000;
  if (stationAttemptActive_ && now - lastReconnectMs_ >= retryMs) {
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
