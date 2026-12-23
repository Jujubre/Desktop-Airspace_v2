#pragma once
#include <ArduinoJson.h>

namespace micro_radar {
template <typename Config>
inline void readSetupProgress(const JsonDocument& doc,Config& config) {
  // Existing devices keep their configuration and land on the overview.
  // Fresh devices persist explicit false values until the assistant finishes.
  config.setupCompleted=doc["setupCompleted"].is<bool>() ? doc["setupCompleted"].as<bool>() : config.wifiSsid.length()>0;
  config.locationConfigured=doc["locationConfigured"].is<bool>() ? doc["locationConfigured"].as<bool>() : config.setupCompleted;
}
template <typename Config>
inline void writeSetupProgress(JsonDocument& doc,const Config& config) {
  doc["setupCompleted"]=config.setupCompleted;
  doc["locationConfigured"]=config.locationConfigured;
}
inline bool setupCanFinish(bool wifiConnected,bool locationConfigured) {
  return wifiConnected && locationConfigured;
}
}  // namespace micro_radar
