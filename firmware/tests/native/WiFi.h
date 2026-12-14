#pragma once
#include "Arduino.h"

enum wl_status_t { WL_DISCONNECTED, WL_CONNECTED, WL_NO_SSID_AVAIL };
enum wifi_mode_t { WIFI_OFF, WIFI_STA, WIFI_AP, WIFI_AP_STA };
struct FakeIp {
  String toString() const { return "192.168.4.1"; }
};
struct FakeWiFi {
  wl_status_t currentStatus {WL_DISCONNECTED};
  wifi_mode_t currentMode {WIFI_OFF};
  bool autoReconnect {true};
  bool apSucceeds {true};
  int apAttempts {0};
  int apStops {0};
  int reconnects {0};
  int connections {0};
  String ssid;
  String password;
  void persistent(bool) {}
  void setSleep(bool) {}
  void setAutoReconnect(bool value) { autoReconnect = value; }
  void disconnect(bool off, bool erase) {
    // Recovery must never erase saved driver credentials or switch Wi-Fi off.
    if (off || erase) __builtin_trap();
    currentStatus = WL_DISCONNECTED;
  }
  void mode(wifi_mode_t value) { currentMode = value; }
  bool softAP(const char*) { ++apAttempts; return apSucceeds; }
  bool softAPdisconnect(bool) { ++apStops; return true; }
  FakeIp softAPIP() const { return {}; }
  FakeIp localIP() const { return {}; }
  wl_status_t status() const { return currentStatus; }
  void begin(const char* name, const char* secret) {
    ssid = name;
    password = secret;
    ++connections;
  }
  void reconnect() { ++reconnects; }
};
extern FakeWiFi WiFi;
