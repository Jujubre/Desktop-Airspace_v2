#pragma once
#include "FlightTrack.h"
#include <ArduinoJson.h>

namespace micro_radar { namespace flight {
inline bool number(JsonVariantConst value) {
  return value.is<double>() && isfinite(value.as<double>());
}
inline bool coordinate(JsonVariantConst value,double limit) {
  return number(value) && fabs(value.as<double>())<=limit;
}
inline bool hexValid(const char* value) {
  if (strlen(value)!=6) return false;
  for (unsigned i=0;i<6;++i)
    if (!((value[i]>='0' && value[i]<='9') || (value[i]>='a' && value[i]<='f') || (value[i]>='A' && value[i]<='F'))) return false;
  return true;
}
// Returns false for a malformed response. An empty ac array is a valid absence.
inline bool decodePositions(JsonVariantConst root,Snapshot& data,uint32_t now,uint32_t epoch=0) {
  if (!root["ac"].is<JsonArrayConst>()) return false;
  JsonObjectConst selected;
  const char* selectedHex="";
  for (JsonObjectConst row:root["ac"].as<JsonArrayConst>()) {
    char callsign[9] {};
    normalizeIdentifier(row["flight"] | "",callsign,sizeof(callsign));
    const char* hex=row["hex"] | "";
    if (strcmp(callsign,data.callsign) || !hexValid(hex)) continue;
    if (data.hex[0] && strcasecmp(data.hex,hex)) continue;
    if (!selected.isNull() && strcasecmp(selectedHex,hex)) {
      data.ambiguous=true;
      snprintf(data.message,sizeof(data.message),"More than one aircraft; tracking paused");
      return true;
    }
    if (!selected.isNull() && number(selected["seen_pos"]) &&
        (!number(row["seen_pos"]) || selected["seen_pos"].as<double>()<row["seen_pos"].as<double>())) continue;
    selected=row; selectedHex=hex;
  }
  data.ambiguous=false;
  data.failed=false;
  if (selected.isNull()) {
    data.noPositionReported=true;
    snprintf(data.message,sizeof(data.message),"No matching aircraft in provider coverage");
    return true;
  }
  if (!coordinate(selected["lat"],90) || !coordinate(selected["lon"],180)) {
    data.noPositionReported=true;
    snprintf(data.message,sizeof(data.message),"Aircraft found without a usable position");
    return true;
  }
  Position p;
  p.latitude=selected["lat"].as<double>(); p.longitude=selected["lon"].as<double>();
  if (number(selected["seen_pos"]) && selected["seen_pos"].as<double>()>=0 && selected["seen_pos"].as<double>()<UINT32_MAX)
    p.ageSec=static_cast<uint32_t>(ceil(selected["seen_pos"].as<double>()));
  if (epoch && p.ageSec!=UINT32_MAX) {
    // seen_pos is relative to the server snapshot, not HTTP receipt. A cached
    // response must not turn an old position into a new one at every poll.
    double sourceEpoch=number(root["now"]) ? root["now"].as<double>() : 0;
    if (sourceEpoch>100000000000.0) sourceEpoch/=1000.0;
    if (sourceEpoch<1700000000 || sourceEpoch>epoch+300.0) p.ageSec=UINT32_MAX;
    else if (epoch>sourceEpoch) {
      const double age=p.ageSec+ceil(epoch-sourceEpoch);
      p.ageSec=age>=UINT32_MAX ? UINT32_MAX : static_cast<uint32_t>(age);
    }
  }
  p.hasAltitude=number(selected["alt_baro"]) && fabs(selected["alt_baro"].as<double>())<100000;
  if (p.hasAltitude) p.altitudeFt=selected["alt_baro"].as<int32_t>();
  p.hasSpeed=number(selected["gs"]) && selected["gs"].as<double>()>=0 && selected["gs"].as<double>()<2000;
  if (p.hasSpeed) p.speedKt=selected["gs"].as<double>();
  p.hasTrack=number(selected["track"]) && selected["track"].as<double>()>=0 && selected["track"].as<double>()<360;
  if (p.hasTrack) p.trackDeg=selected["track"].as<double>();
  p.hasVerticalRate=number(selected["baro_rate"]) && fabs(selected["baro_rate"].as<double>())<20000;
  if (p.hasVerticalRate) p.verticalRateFpm=selected["baro_rate"].as<int32_t>();
  const char* altitude=selected["alt_baro"] | "";
  p.hasGround=!strcmp(altitude,"ground") || p.hasAltitude;
  p.onGround=!strcmp(altitude,"ground");
  if (data.hasPosition && p.ageSec>positionAge(data,now)) return true;
  acceptPosition(data,p,selectedHex,now);
  data.source=Source::AdsbFi;
  snprintf(data.message,sizeof(data.message),"%s",p.ageSec==UINT32_MAX ? "Position timestamp unavailable" : "Data: adsb.fi");
  return true;
}
// An unbound callsign can be reused daily. After midnight require an airborne
// report consistent with departure before midnight on the reference route.
inline bool overnightWindow(const Snapshot& data,uint32_t epoch){
  const uint32_t start=dateEpoch(data.target.date);
  return start && epoch>=start+86400 && epoch<start+86400+18*3600 && data.hasRoute;
}
inline bool crossedMidnight(const Snapshot& data,double lat,double lon,uint32_t stamp,double speedKt=0,double trackDeg=-1){
  if(!overnightWindow(data,stamp))return false;
  const double flown=cityDistanceKm(data.originLat,data.originLon,lat,lon);
  const double left=cityDistanceKm(lat,lon,data.destinationLat,data.destinationLon);
  const double route=cityDistanceKm(data.originLat,data.originLon,data.destinationLat,data.destinationLon);
  const unsigned elapsed=stamp-dateEpoch(data.target.date)-86400;
  if (left>=route || flown+left>=route*1.25+150) return false;
  if (flown>elapsed*(750.0*1.852/3600)+50) return true;
  // Estimate departure only in cruise, allowing for wind and speed changes.
  if (speedKt<300 || speedKt>650 || trackDeg<0) return false;
  const double bearing=cityBearing(lat,lon,data.destinationLat,data.destinationLon);
  return fabs(remainder(trackDeg-bearing,360.0))<45 && flown>(elapsed+1200)*(speedKt*1.852/3600)+50;
}
inline bool needsFallback(const Snapshot& data,uint32_t now,uint32_t epoch) {
  if (!identifierValid(data.callsign) || data.ambiguous || data.arrivedAt || data.stoppedOnGround) return false;
  const uint32_t start=dateEpoch(data.target.date);
  if (!start || epoch<start || (epoch>=start+86400 && !data.hex[0] && !overnightWindow(data,epoch))) return false;
  return data.source==Source::AdsbLol || data.source==Source::AdsbFi || positionAge(data,now)>90;
}
inline bool decodeFallback(JsonVariantConst root,Snapshot& data,uint32_t now,uint32_t epoch,Source source) {
  if (!needsFallback(data,now,epoch) || !number(root["now"])) return false;
  double stamp=root["now"].as<double>();
  if (stamp>1e11) stamp/=1000;
  if (stamp>epoch+30 || stamp<epoch-90) return false;
  Snapshot candidate=data;
  if (!decodePositions(root,candidate,now,epoch) || candidate.ambiguous || candidate.noPositionReported ||
      candidate.receivedMs!=now || candidate.position.ageSec>90 || candidate.source!=Source::AdsbFi) return false;
  if (!data.hex[0] && epoch>=dateEpoch(data.target.date)+86400) {
    const auto& p=candidate.position;
    if (!p.hasAltitude || p.altitudeFt<2000 || p.onGround ||
        !crossedMidnight(data,p.latitude,p.longitude,epoch-p.ageSec,
                         p.hasSpeed?p.speedKt:0,p.hasTrack?p.trackDeg:-1))return false;
  }
  data=candidate;
  data.source=source;
  snprintf(data.message,sizeof(data.message),"%s",source==Source::AdsbLol?"Data: ADSB.lol":"Data: adsb.fi");
  return true;
}
inline bool decodeRoute(JsonVariantConst root,Snapshot& data) {
  JsonObjectConst route=root["response"]["flightroute"].as<JsonObjectConst>();
  if (route.isNull()) return false;
  char resolved[9] {};
  normalizeIdentifier(route["callsign_icao"] | "",resolved,sizeof(resolved));
  if (!identifierValid(resolved)) return false;
  // An explicit override is authoritative, even if the database has another route.
  if (data.target.callsign[0] && strcmp(data.target.callsign,resolved)) return false;
  snprintf(data.callsign,sizeof(data.callsign),"%s",resolved);
  char commercial[9] {};
  normalizeIdentifier(route["callsign_iata"] | "",commercial,sizeof(commercial));
  if (identifierValid(commercial)) snprintf(data.commercialFlight,sizeof(data.commercialFlight),"%s",commercial);
  auto origin=route["origin"], destination=route["destination"];
  const char* from=origin["iata_code"] | "", *to=destination["iata_code"] | "";
  data.hasRoute=strlen(from)==3 && strlen(to)==3 && coordinate(origin["latitude"],90) &&
    coordinate(origin["longitude"],180) && coordinate(destination["latitude"],90) && coordinate(destination["longitude"],180);
  if (data.hasRoute) {
    snprintf(data.origin,sizeof(data.origin),"%s",from); snprintf(data.destination,sizeof(data.destination),"%s",to);
    auto label=[](char* out,size_t capacity,const char* value) {
      size_t n=strlen(value);
      if(n>=capacity){
        n=capacity-1;
        while(n && (uint8_t(value[n])&0xc0)==0x80)--n;
      }
      memcpy(out,value,n);out[n]=0;
    };
    label(data.originCity,sizeof(data.originCity),origin["municipality"] | "");
    label(data.destinationCity,sizeof(data.destinationCity),destination["municipality"] | "");
    label(data.originCountry,sizeof(data.originCountry),origin["country_name"] | "");
    label(data.destinationCountry,sizeof(data.destinationCountry),destination["country_name"] | "");
    data.originLat=origin["latitude"].as<double>(); data.originLon=origin["longitude"].as<double>();
    data.destinationLat=destination["latitude"].as<double>(); data.destinationLon=destination["longitude"].as<double>();
  }
  return true;
}
inline bool sameFlightNumber(const char* first,const char* second) {
  char a[9] {},b[9] {};
  normalizeIdentifier(first,a,sizeof(a)); normalizeIdentifier(second,b,sizeof(b));
  if (!identifierValid(a) || !identifierValid(b)) return false;
  unsigned i=0,j=0;
  // Two-letter IATA prefixes may also contain a digit (e.g. B6).
  if (a[0]!=b[0] || a[1]!=b[1]) return false;
  i=j=2;
  if (a[2]>='A' && a[2]<='Z') {
    if (a[2]!=b[2]) return false;
    i=j=3;
  }
  while (a[i]=='0' && a[i+1]>='0' && a[i+1]<='9') ++i;
  while (b[j]=='0' && b[j+1]>='0' && b[j+1]<='9') ++j;
  return !strcmp(a+i,b+j);
}
inline bool decodeAdsc(JsonVariantConst root,Snapshot& data,uint32_t now,uint32_t epoch) {
  const JsonArrayConst rows=root["reports"].is<JsonArrayConst>() ? root["reports"].as<JsonArrayConst>() : root["messages"].as<JsonArrayConst>();
  if (rows.isNull()) return false;
  JsonObjectConst selected;
  const char* selectedHex="";
  double newest=0;
  for (JsonObjectConst row:rows) {
    const char* hex=row["hex"] | "";
    if (!hexValid(hex) || (data.hex[0] && strcasecmp(hex,data.hex))) continue;
    const char* commercial=row["flight"] | "";
    const char* radio=row["adsb"]["flight"] | "";
    const bool commercialMatch=sameFlightNumber(commercial,data.commercialFlight),radioMatch=sameFlightNumber(radio,data.callsign);
    if (!commercialMatch && !radioMatch) continue;
    if (!data.hex[0] && (!commercialMatch || (identifierValid(radio) && !radioMatch))) continue;
    const auto report=row["adsc"];
    if (!coordinate(report["lat"],90) || !coordinate(report["lon"],180) || !number(report["timestamp"])) continue;
    const double stamp=report["timestamp"].as<double>();
    if (stamp<1700000000 || stamp>epoch || epoch-stamp>3600) continue;
    if (!data.hex[0] && stamp<dateEpoch(data.target.date)) continue;
    if (!selected.isNull() && strcasecmp(selectedHex,hex)) {
      data.ambiguous=true;
      snprintf(data.message,sizeof(data.message),"Multiple ADS-C aircraft; tracking paused");
      return true;
    }
    if (selected.isNull() || stamp>newest) { selected=row; selectedHex=hex; newest=stamp; }
  }
  if (selected.isNull()) return true;
  const auto report=selected["adsc"];
  Position position;
  position.latitude=report["lat"].as<double>(); position.longitude=report["lon"].as<double>();
  position.ageSec=static_cast<uint32_t>(ceil(epoch-newest));
  if (data.hasPosition && positionAge(data,now)<=position.ageSec) return true;
  position.hasAltitude=number(report["alt_ft"]) && fabs(report["alt_ft"].as<double>())<100000;
  if (position.hasAltitude) position.altitudeFt=report["alt_ft"].as<int32_t>();
  // Never combine a report with an independently aged ADS-B speed/heading.
  acceptPosition(data,position,selectedHex,now);
  data.source=Source::AvioAdsc;
  snprintf(data.message,sizeof(data.message),"ADS-C report / AvioADSB (CC BY-NC 4.0)");
  return true;
}
} }
