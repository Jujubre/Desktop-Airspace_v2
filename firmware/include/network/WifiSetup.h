#pragma once

#include <Arduino.h>

namespace micro_radar {

// All connection changes run on the application loop, never a web/provider task.
class WifiSetup {
 public:
  static constexpr const char* kSsid = "DesktopAirspace-Setup";
  static constexpr uint32_t kSetupDurationMs = 5UL * 60 * 1000;
  static constexpr uint32_t kHandoffMs = 6000;
  void begin(const String& ssid, const String& password, bool setupCompleted);
  void tick(uint32_t now);
  void updateCredentials(const String& ssid, const String& password, bool setupCompleted);
  void startSetup();
  void stopSetup();
  void retrySavedNetwork();
  bool initialSetup() const { return !setupCompleted_; }
  bool phoneConnected() const;
  bool connected() const { return wasConnected_; }
  bool active() const { return setupActive_; }
  bool apReady() const { return apReady_; }
  bool hasSavedNetwork() const { return !ssid_.isEmpty(); }
  bool connecting() const { return stationAttemptActive_ && !wasConnected_ && !offlineMenuShown_; }
  uint16_t secondsRemaining(uint32_t now) const;
  const String& ssid() const { return ssid_; }
  bool takeMenuRequest();
  bool takeCloseRequest();

 private:
  void startAccessPoint();
  void closeAccessPoint();
  String ssid_;
  String password_;
  uint32_t lastConnectedMs_ {0};
  uint32_t lastReconnectMs_ {0};
  uint32_t lastApAttemptMs_ {0};
  uint32_t setupStartedMs_ {0};
  uint32_t handoffStartedMs_ {0};
  bool setupCompleted_ {false};
  bool setupActive_ {false};
  bool apReady_ {false};
  bool menuRequested_ {false};
  bool wasConnected_ {false};
  bool closeRequested_ {false};
  bool stationAttemptActive_ {false};
  bool offlineMenuShown_ {false};
};

}  // namespace micro_radar
