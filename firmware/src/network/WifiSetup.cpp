#include "network/WifiSetup.h"

#include <WiFi.h>
#include <AsyncUDP.h>
#include "network/PortalDns.h"

namespace micro_radar {

static AsyncUDP portalDns;

void WifiSetup::begin(const String& ssid, const String& password, bool setupCompleted) {
  ssid_ = ssid;
  password_ = password;
  setupCompleted_ = setupCompleted;
  WiFi.persistent(false);
  WiFi.mode(WIFI_OFF);
  delay(150);
  retrySavedNetwork();
  WiFi.setSleep(false);
}

void WifiSetup::startAccessPoint() {
  if (!setupActive_) return;
  lastApAttemptMs_ = millis();
  const IPAddress ip(192,168,4,1);
  apReady_ = WiFi.softAPConfig(ip, ip, IPAddress(255,255,255,0), IPAddress(192,168,4,2), ip)
             && WiFi.softAP(kSsid);
  if (apReady_) {
    portalDns.onPacket([ip](AsyncUDPPacket& packet) {
      uint8_t reply[288];
      const uint8_t address[] = {ip[0], ip[1], ip[2], ip[3]};
      const size_t length = portalReply(packet.data(), packet.length(), address, reply);
      if (length) packet.write(reply, length);
    });
    if (!portalDns.listen(ip, 53)) Serial.println("Setup DNS failed");
  }
  Serial.printf("Setup AP %s: %s, IP: %s\n", kSsid, apReady_ ? "started" : "failed", WiFi.softAPIP().toString().c_str());
}

void WifiSetup::startSetup() {
  wasConnected_ = closeRequested_ = false;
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
  portalDns.close();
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
  wasConnected_ = closeRequested_ = false;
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

void WifiSetup::updateCredentials(const String& ssid, const String& password, bool setupCompleted) {
  if (setupCompleted != setupCompleted_) {
    setupCompleted_ = setupCompleted;
    menuRequested_ = !setupCompleted;
    closeRequested_ = setupCompleted;
  }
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
  if (stationAttemptActive_ && WiFi.status() == WL_CONNECTED && uint32_t(WiFi.localIP()) != 0) {
    if (!wasConnected_) {
      // Let the phone fetch the home IP before the setup network disappears.
      handoffStartedMs_ = now;
      if (setupActive_ && (setupCompleted_ || !phoneConnected())) closeAccessPoint();
      closeRequested_ = setupCompleted_;
      if (!setupCompleted_) menuRequested_ = true;
      Serial.printf("Wi-Fi connected: IP=%s\n", WiFi.localIP().toString().c_str());
    }
    if (setupActive_ && (setupCompleted_ || now - handoffStartedMs_ >= kHandoffMs)) closeAccessPoint();
    wasConnected_ = true;
    lastConnectedMs_ = now;
    offlineMenuShown_ = false;
    return;
  }
  if (wasConnected_ && setupActive_) closeAccessPoint();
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

bool WifiSetup::phoneConnected() const {
  return apReady_ && WiFi.softAPgetStationNum() > 0;
}

bool WifiSetup::takeMenuRequest() {
  const bool requested = menuRequested_;
  menuRequested_ = false;
  return requested;
}

bool WifiSetup::takeCloseRequest() {
  const bool requested = closeRequested_;
  closeRequested_ = false;
  return requested;
}

}  // namespace micro_radar
