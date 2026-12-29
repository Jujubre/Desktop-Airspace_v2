#pragma once
#include "Arduino.h"

enum wl_status_t { WL_DISCONNECTED, WL_CONNECTED, WL_NO_SSID_AVAIL };
enum wifi_mode_t { WIFI_OFF, WIFI_STA, WIFI_AP, WIFI_AP_STA };
struct FakeIp {
  operator uint32_t() const { return value; }
  uint32_t value {1};
  String toString() const { return "192.168.4.1"; }
};
struct IPAddress {
  uint8_t bytes[4];
  IPAddress(uint8_t a,uint8_t b,uint8_t c,uint8_t d) : bytes{a,b,c,d} {}
  uint8_t operator[](int i) const { return bytes[i]; }
};
struct FakeWiFi {
  bool softAPConfig(IPAddress ip, IPAddress, IPAddress, IPAddress, IPAddress dns) {
    return ip[3] == 1 && dns[3] == 1;
  }
  wl_status_t currentStatus {WL_DISCONNECTED};
  wifi_mode_t currentMode {WIFI_OFF};
  bool autoReconnect {true};
  unsigned clients {0};
  FakeIp stationIp;
  unsigned softAPgetStationNum() const { return clients; }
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
  FakeIp localIP() const { return stationIp; }
  wl_status_t status() const { return currentStatus; }
  void begin(const char* name, const char* secret) {
    ssid = name;
    password = secret;
    ++connections;
  }
  void reconnect() { ++reconnects; }
};
extern FakeWiFi WiFi;
