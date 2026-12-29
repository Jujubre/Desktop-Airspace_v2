#pragma once
#include "FlightDecode.h"
#include <initializer_list>

namespace micro_radar { namespace flight {
// Receiver event time, never the flight's aggregate updatedAt.
inline uint32_t airframesEpoch(const char* text) {
  if (strlen(text)<20 || text[10]!='T' || text[13]!=':' || text[16]!=':') return 0;
  char day[11] {}; memcpy(day,text,10);
  const uint32_t start=dateEpoch(day);
  for (unsigned i: {11U,12U,14U,15U,17U,18U}) if (text[i]<'0' || text[i]>'9') return 0;
  const unsigned hour=(text[11]-'0')*10+text[12]-'0',minute=(text[14]-'0')*10+text[15]-'0',second=(text[17]-'0')*10+text[18]-'0';
  size_t end=19;
  if (text[end]=='.') { ++end; const size_t begin=end; while (text[end]>='0' && text[end]<='9') ++end; if (begin==end) return 0; }
  if (!start || hour>23 || minute>59 || second>59 || text[end]!='Z' || text[end+1]) return 0;
  return start+hour*3600+minute*60+second;
}
inline bool airframesIdentity(JsonObjectConst row,const Snapshot& data) {
  const char* hex=row["airframe"]["icao"] | "";
  if (!hexValid(hex) || (data.hex[0] && strcasecmp(hex,data.hex))) return false;
  const uint64_t id=row["flight"]["id"] | uint64_t(0);
  if (!id || (data.airframesFlightId && id!=data.airframesFlightId)) return false;
  const auto flight=row["flight"];
  auto matches=[&](const char* field) { return sameFlightNumber(field,data.target.number) ||
    sameFlightNumber(field,data.commercialFlight) || (data.callsign[0] && sameFlightNumber(field,data.callsign)); };
  const char* linked=flight["flight"] | "";
  if (linked[0] && !matches(linked)) return false;
  const char* fields[]={flight["flight"] | "",flight["flightIata"] | "",flight["flightIcao"] | "",row["flightNumber"] | ""};
  for (const char* field:fields) if (matches(field)) return true;
  return false;
}
inline void readFlightTimes(JsonVariantConst record,Snapshot& data,uint32_t epoch) {
  const uint32_t day=dateEpoch(data.target.date);
  auto update=[&](const char* field,uint32_t& value,bool actual) {
    const auto stamp=airframesEpoch(record[field] | "");
    if(stamp && stamp>=day && stamp<day+172800 && (!actual || stamp<=epoch))value=stamp;
  };
  update("departureTimeActual",data.departedAt,true);
  update("departureTimeScheduled",data.departurePlan,false);
  update("arrivalTimeScheduled",data.arrivalPlan,false);
  update("arrivalTimeEstimated",data.arrivalEstimate,false);
}
inline bool applyFlightArrival(JsonVariantConst record,Snapshot& data,uint32_t epoch) {
  if (data.arrivedAt || !data.hex[0] || !data.airframesFlightId ||
      record["id"].as<uint64_t>()!=data.airframesFlightId) return false;
  const char* hex=record["airframe"]["icao"] | "";
  if(hex[0] && (!hexValid(hex) || strcasecmp(hex,data.hex)))return false;
  const char* commercial=record["flight"] | "";
  auto matches=[&](const char* value){return sameFlightNumber(value,data.target.number) || sameFlightNumber(value,data.commercialFlight) || (data.callsign[0] && sameFlightNumber(value,data.callsign));};
  if((commercial[0] && !matches(commercial)) || (!matches(commercial) && !matches(record["flightIcao"] | "")))return false;
  readFlightTimes(record,data,epoch);
  uint32_t stamp=airframesEpoch(record["arrivalTimeActual"] | "");
  if (!stamp) {
    const char* phase=record["phase"] | "",*source=record["phaseSource"] | "";
    if ((strcmp(phase,"arrived") && strcmp(phase,"landed")) ||
        (strcmp(source,"oooi") && strcmp(source,"times")))return false;
    stamp=airframesEpoch(record["phaseAt"] | "");
  }
  if (!stamp || stamp<dateEpoch(data.target.date) || stamp>epoch)return false;
  data.arrivedAt=stamp;data.stoppedOnGround=true;data.failed=false;data.hasCorrection=false;
  snprintf(data.message,sizeof(data.message),"Arrival confirmed by Airframes");
  return true;
}
inline bool decodeAirframes(JsonVariantConst root,Snapshot& data,uint32_t now,uint32_t epoch) {
  const auto rows=root["messages"].as<JsonArrayConst>();
  if (rows.isNull()) return false;
  JsonObjectConst selected;
  uint32_t newest=0;
  const uint32_t start=dateEpoch(data.target.date);
  for (JsonObjectConst row:rows) {
    if (!airframesIdentity(row,data) || !coordinate(row["latitude"],90) || !coordinate(row["longitude"],180)) continue;
    const uint32_t stamp=airframesEpoch(row["timestamp"] | "");
    if (!stamp || stamp>epoch || epoch-stamp>86400 || stamp<start) continue;
    if (!data.airframesFlightId && stamp>=start+86400) {
      const auto instance=row["flight"];
      uint32_t departure=airframesEpoch(instance["departureTimeActual"] | "");
      if (!departure) departure=airframesEpoch(instance["departureTimeScheduled"] | "");
      if (departure) {
        if (departure<start || departure>=start+86400 || departure>stamp)continue;
      } else if (!data.hex[0] && !crossedMidnight(data,row["latitude"].as<double>(),row["longitude"].as<double>(),stamp))continue;
    }
    if (!selected.isNull() && (strcasecmp(selected["airframe"]["icao"] | "",row["airframe"]["icao"] | "") ||
        selected["flight"]["id"].as<uint64_t>()!=row["flight"]["id"].as<uint64_t>())) {
      data.ambiguous=true;
      snprintf(data.message,sizeof(data.message),"Multiple Airframes flights; tracking paused");
      return true;
    }
    if (stamp>newest) { newest=stamp; selected=row; }
  }
  data.failed=false; data.ambiguous=false;
  if (selected.isNull()) {
    data.noPositionReported=true;
    snprintf(data.message,sizeof(data.message),"No matching position in Airframes coverage");
    return true;
  }
  // Arrival metadata can change while the last position report is unchanged.
  if(applyFlightArrival(selected["flight"],data,epoch))return true;
  Position position;
  position.latitude=selected["latitude"].as<double>(); position.longitude=selected["longitude"].as<double>();
  position.ageSec=epoch-newest;
  if (data.hasPosition && positionAge(data,now)<=position.ageSec) return true;
  // Only an altitude carried by this individual report is contemporaneous.
  position.hasAltitude=number(selected["altitude"]) && fabs(selected["altitude"].as<double>())<100000;
  if (position.hasAltitude) position.altitudeFt=selected["altitude"].as<int32_t>();
  uint32_t previousStamp=0;
  auto motion=[&](double latitude,double longitude,uint32_t stamp) {
    if (stamp>=newest || newest-stamp<30 || newest-stamp>1800 || stamp<=previousStamp) return;
    const double speed=cityDistanceKm(latitude,longitude,position.latitude,position.longitude)/1.852*3600/(newest-stamp);
    if (!isfinite(speed) || speed<50 || speed>750) return;
    position.speedKt=speed;
    position.trackDeg=fmod(cityBearing(position.latitude,position.longitude,latitude,longitude)+180,360);
    position.hasSpeed=position.hasTrack=position.motionDerived=true;
    previousStamp=stamp;
  };
  const uint32_t oldAge=positionAge(data,now);
  if (data.hasPosition && oldAge!=UINT32_MAX && oldAge<=epoch) motion(data.position.latitude,data.position.longitude,epoch-oldAge);
  for (JsonObjectConst row:rows) {
    if (!airframesIdentity(row,data) || strcasecmp(row["airframe"]["icao"] | "",selected["airframe"]["icao"] | "") ||
        row["flight"]["id"].as<uint64_t>()!=selected["flight"]["id"].as<uint64_t>() ||
        !coordinate(row["latitude"],90) || !coordinate(row["longitude"],180)) continue;
    motion(row["latitude"].as<double>(),row["longitude"].as<double>(),airframesEpoch(row["timestamp"] | ""));
  }
  acceptPosition(data,position,selected["airframe"]["icao"] | "",now,true);
  data.airframesFlightId=selected["flight"]["id"].as<uint64_t>();
  data.lastReportEpoch=newest;
  char callsign[9] {}; normalizeIdentifier(selected["flight"]["flightIcao"] | "",callsign,sizeof(callsign));
  if (identifierValid(callsign) && !data.target.callsign[0]) snprintf(data.callsign,sizeof(data.callsign),"%s",callsign);
  data.source=Source::Airframes;
  if(applyFlightArrival(selected["flight"],data,epoch))return true;
  snprintf(data.message,sizeof(data.message),"Airframes / %s",selected["sourceType"] | "datalink");
  return true;
}

// Persist nextAt before sending: reboot/phone edits cannot reset the cadence.
struct AirframesSchedule {
  static constexpr uint32_t interval=180;
  uint32_t nextAt {};
  uint8_t failures {};
  bool due(uint32_t epoch) const { return epoch>=1700000000 && epoch>=nextAt; }
  void consume(uint32_t epoch) { nextAt=epoch+interval; }
  void success() { failures=0; }
  void failure(uint32_t epoch,uint32_t retry=0) {
    if (failures<4) ++failures;
    uint32_t seconds=interval<<(failures-1);
    if (seconds>900) seconds=900;
    if (retry>seconds) seconds=retry>86400 ? 86400 : retry;
    nextAt=epoch+seconds;
  }
};
} }
