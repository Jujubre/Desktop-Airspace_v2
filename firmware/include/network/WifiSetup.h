#pragma once

#include <Arduino.h>

namespace micro_radar {

// All connection changes run on the application loop, never a web/provider task.
class WifiSetup {
 public:
  static constexpr const char* kSsid = "DesktopAirspace-Setup";
  void begin(const String& ssid, const String& password);
  void tick(uint32_t now);
  void updateCredentials(const String& ssid, const String& password);
  void startSetup();
  void retrySavedNetwork();
  bool active() const { return setupActive_; }
  bool apReady() const { return apReady_; }
  bool hasSavedNetwork() const { return !ssid_.isEmpty(); }
  bool connecting() const { return !setupActive_ && hasSavedNetwork() && !wasConnected_; }
  const String& ssid() const { return ssid_; }
  bool takeMenuRequest();
  bool takeConnectedEvent();

 private:
  void startAccessPoint();
  String ssid_;
  String password_;
  uint32_t lastConnectedMs_ {0};
  uint32_t lastReconnectMs_ {0};
  uint32_t lastApAttemptMs_ {0};
  bool setupActive_ {false};
  bool apReady_ {false};
  bool menuRequested_ {false};
  bool wasConnected_ {false};
  bool connectedEvent_ {false};
};

}  // namespace micro_radar
