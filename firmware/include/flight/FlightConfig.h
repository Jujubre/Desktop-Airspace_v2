#pragma once
#include "config/Config.h"
#include "FlightTrack.h"
#include <ArduinoJson.h>

namespace micro_radar {
inline flight::Target flightTarget(const AppConfig& config) {
  flight::Target target;
  target.enabled=config.followEnabled; target.autoSwitch=config.followAutoSwitch;
  snprintf(target.name,sizeof(target.name),"%s",config.followName.c_str());
  snprintf(target.date,sizeof(target.date),"%s",config.followDate.c_str());
  flight::normalizeIdentifier(config.followFlight.c_str(),target.number,sizeof(target.number));
  flight::normalizeIdentifier(config.followCallsign.c_str(),target.callsign,sizeof(target.callsign));
  return target;
}
inline bool validFlightConfig(const AppConfig& config) {
  return config.followName.length()<49 && config.followFlight.length()<9 && config.followCallsign.length()<9 &&
    config.followDate.length()<11 && flight::valid(flightTarget(config));
}
inline void writeFlightConfig(JsonDocument& doc,const AppConfig& cfg) {
  doc["followEnabled"]=cfg.followEnabled;
  doc["followAutoSwitch"]=cfg.followAutoSwitch;
  doc["followName"]=cfg.followName;
  doc["followFlight"]=cfg.followFlight;
  doc["followCallsign"]=cfg.followCallsign;
  doc["followDate"]=cfg.followDate;
}
inline void readFlightConfig(const JsonDocument& doc,AppConfig& cfg) {
  if (!doc["followEnabled"].isNull()) cfg.followEnabled=doc["followEnabled"].as<bool>();
  if (!doc["followAutoSwitch"].isNull()) cfg.followAutoSwitch=doc["followAutoSwitch"].as<bool>();
  if (!doc["followName"].isNull()) cfg.followName=doc["followName"].as<String>();
  if (!doc["followFlight"].isNull()) cfg.followFlight=doc["followFlight"].as<String>();
  if (!doc["followCallsign"].isNull()) cfg.followCallsign=doc["followCallsign"].as<String>();
  if (!doc["followDate"].isNull()) cfg.followDate=doc["followDate"].as<String>();
}
}
