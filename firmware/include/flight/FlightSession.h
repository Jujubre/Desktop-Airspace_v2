#pragma once
#include "FlightDecode.h"

namespace micro_radar { namespace flight {
// Store only a validated flight-instance lock, bound to the configured journey.
// Positions are fetched again after boot; no old observation is made fresh.
inline bool writeSession(const Snapshot& data,JsonDocument& record) {
  if (!valid(data.target) || (!data.target.enabled && !data.arrivedAt) || !hexValid(data.hex) ||
      !data.airframesFlightId || data.lastReportEpoch<dateEpoch(data.target.date) ||
      (data.arrivedAt && data.arrivedAt<dateEpoch(data.target.date))) return false;
  record.clear();
  record["v"]=1;
  record["flight"]=data.target.number;
  record["date"]=data.target.date;
  record["override"]=data.target.callsign;
  record["hex"]=data.hex;
  record["id"]=data.airframesFlightId;
  record["reportAt"]=data.lastReportEpoch;
  if(data.arrivedAt)record["arrivedAt"]=data.arrivedAt;
  return true;
}
inline bool restoreSession(JsonVariantConst record,Snapshot& data) {
  const bool completed=record["arrivedAt"].is<uint32_t>() && record["arrivedAt"].as<uint32_t>()>=dateEpoch(data.target.date) && record["arrivedAt"].as<uint32_t>()>0;
  if(!record["arrivedAt"].isNull() && !completed)return false;
  if (!valid(data.target) || (!data.target.enabled && !completed) || !record["v"].is<uint8_t>() || record["v"].as<uint8_t>()!=1 ||
      strcmp(record["flight"] | "",data.target.number) || strcmp(record["date"] | "",data.target.date) ||
      strcmp(record["override"] | "",data.target.callsign)) return false;
  const char* hex=record["hex"] | "";
  if (!hexValid(hex) || !record["id"].is<uint64_t>() || !record["id"].as<uint64_t>() ||
      !record["reportAt"].is<uint32_t>() || record["reportAt"].as<uint32_t>()<dateEpoch(data.target.date)) return false;
  snprintf(data.hex,sizeof(data.hex),"%s",hex);
  data.airframesFlightId=record["id"].as<uint64_t>();
  data.lastReportEpoch=record["reportAt"].as<uint32_t>();
  if(completed){data.arrivedAt=record["arrivedAt"].as<uint32_t>();data.stoppedOnGround=true;}
  data.source=Source::Airframes;
  return true;
}
} }
