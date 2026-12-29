#pragma once

#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include "FlightGeometry.h"

namespace micro_radar { namespace flight {

// Plain data shared by the network task, local web panel and renderer.
struct Target {
  bool enabled {};
  bool autoSwitch {true};
  char name[49] {};
  char number[9] {};
  char callsign[9] {};
  char date[11] {}; // UTC departure day, not a provider-confirmed flight instance.
};
enum class Phase : uint8_t { Disabled, ClockWaiting, Scheduled, Waiting, NoPosition, Live, Ground, Stale, Ambiguous, Error, Expired, Arrived };
enum class Source : uint8_t { AdsbFi, AvioAdsc, Airframes, AdsbLol };
struct Position {
  double latitude {}, longitude {};
  double trackDeg {}, speedKt {};
  int32_t altitudeFt {}, verticalRateFpm {};
  uint32_t ageSec {UINT32_MAX};
  bool hasTrack {}, hasSpeed {}, hasAltitude {}, hasVerticalRate {}, hasGround {}, onGround {};
  bool motionDerived {};
};
struct TrailPoint { float latitude {}, longitude {}; };
struct Snapshot {
  Target target {};
  Phase phase {Phase::Disabled};
  char callsign[9] {}, hex[7] {};
  char commercialFlight[9] {};
  Source source {Source::AdsbFi};
  int16_t adsbFiHttpStatus {};
  uint32_t adsbFiCheckedAt {};
  int16_t fallbackHttpStatus {};
  uint32_t fallbackCheckedAt {};
  char origin[4] {}, destination[4] {};
  char originCity[48] {},destinationCity[48] {},originCountry[56] {},destinationCountry[56] {};
  double originLat {}, originLon {}, destinationLat {}, destinationLon {};
  bool hasRoute {}, hasPosition {}, ambiguous {}, failed {};
  bool noPositionReported {};
  int16_t adscHttpStatus {};
  uint32_t adscCheckedAt {};
  int16_t airframesHttpStatus {};
  uint32_t airframesCheckedAt {}, airframesNextAt {};
  uint64_t airframesFlightId {};
  uint32_t lastReportEpoch {};
  uint32_t departedAt {}, departurePlan {}, arrivalPlan {}, arrivalEstimate {};
  uint32_t arrivedAt {}, arrivalCheckedAt {};
  int16_t arrivalHttpStatus {};
  bool airborneSeen {}, stoppedOnGround {};
  Position position {};
  uint32_t receivedMs {};
  bool hasLastAltitude {};
  int32_t lastAltitudeFt {};
  uint32_t lastAltitudeAgeSec {}, lastAltitudeReceivedMs {};
  double correctionLat {}, correctionLon {};
  bool hasCorrection {};
  uint8_t trailCount {};
  TrailPoint trail[64] {};
  char message[80] {};
};

inline void normalizeIdentifier(const char* input, char* output, size_t size) {
  size_t n=0;
  for (const unsigned char* p=reinterpret_cast<const unsigned char*>(input); p && *p; ++p) {
    if (*p==' ' || *p=='\t' || *p=='\r' || *p=='\n') continue;
    if (n+1>=size) { if (size) output[0]=0; return; }
    output[n++]=(*p>='a' && *p<='z') ? *p-'a'+'A' : *p;
  }
  if (size) output[n]=0;
}
inline bool identifierValid(const char* value, bool emptyAllowed=false) {
  const size_t size=strlen(value);
  if (!size) return emptyAllowed;
  if (size<3 || size>8) return false;
  for (size_t i=0;i<size;++i)
    if (!((value[i]>='A' && value[i]<='Z') || (value[i]>='0' && value[i]<='9'))) return false;
  return true;
}
inline bool looksLikeIcaoCallsign(const char* value) {
  if (!identifierValid(value) || strlen(value)<4) return false;
  for (unsigned i=0;i<3;++i) if (value[i]<'A' || value[i]>'Z') return false;
  return value[3]>='0' && value[3]<='9';
}
inline uint32_t dateEpoch(const char* value) {
  if (strlen(value)!=10 || value[4]!='-' || value[7]!='-') return 0;
  for (unsigned i=0;i<10;++i) if (i!=4 && i!=7 && (value[i]<'0' || value[i]>'9')) return 0;
  const int year=(value[0]-'0')*1000+(value[1]-'0')*100+(value[2]-'0')*10+value[3]-'0';
  const int month=(value[5]-'0')*10+value[6]-'0', day=(value[8]-'0')*10+value[9]-'0';
  if (year<2024 || year>2099 || month<1 || month>12 || day<1) return 0;
  const int days[]={31,28,31,30,31,30,31,31,30,31,30,31};
  const bool leap=year%4==0 && (year%100!=0 || year%400==0);
  if (day>days[month-1]+(month==2 && leap ? 1 : 0)) return 0;
  // Gregorian civil date -> days since 1970. Independent of process TZ.
  const int y=year-(month<=2), era=y/400, yoe=y-era*400;
  const int doy=(153*(month+(month>2 ? -3 : 9))+2)/5+day-1;
  return static_cast<uint32_t>((era*146097+yoe*365+yoe/4-yoe/100+doy-719468)*86400LL);
}
inline bool valid(const Target& target) {
  if (!identifierValid(target.number,true) || !identifierValid(target.callsign,true)) return false;
  if (target.date[0] && !dateEpoch(target.date)) return false;
  for (const unsigned char* p=reinterpret_cast<const unsigned char*>(target.name); *p; ++p)
    if (*p<32 || *p==127) return false;
  return !target.enabled || (target.name[0] && identifierValid(target.number) && dateEpoch(target.date));
}
inline bool sameJourney(const Target& a,const Target& b) {
  return !strcmp(a.number,b.number) && !strcmp(a.callsign,b.callsign) && !strcmp(a.date,b.date);
}
inline bool sameFlight(const Target& a,const Target& b) {
  return a.enabled==b.enabled && sameJourney(a,b);
}
inline void configure(Snapshot& data,const Target& target) {
  if (!sameFlight(data.target,target) && !(data.arrivedAt && sameJourney(data.target,target))) data=Snapshot{};
  data.target=target;
  if (!data.commercialFlight[0]) snprintf(data.commercialFlight,sizeof(data.commercialFlight),"%s",target.number);
}
inline uint32_t positionAge(const Snapshot& data,uint32_t now) {
  if (!data.hasPosition || data.position.ageSec==UINT32_MAX) return UINT32_MAX;
  const uint32_t elapsed=(now-data.receivedMs)/1000;
  return elapsed>UINT32_MAX-data.position.ageSec ? UINT32_MAX : elapsed+data.position.ageSec;
}
inline bool idleDisplay(const Snapshot& data) {
  return !data.target.enabled || data.arrivedAt || data.stoppedOnGround || !data.hasPosition || data.phase==Phase::Expired;
}
struct DisplayPosition {
  Position position;
  bool estimated {}, limited {};
  uint8_t approximation {};
};
inline const char* estimateLabel(uint8_t level) {
  return level>=3 ? "VERY APPROXIMATE POSITION" : level>=2 ? "APPROXIMATE POSITION" : "ESTIMATED POSITION";
}
inline DisplayPosition displayPosition(const Snapshot& data,uint32_t now) {
  DisplayPosition result;
  result.position=data.position;
  const uint32_t age=positionAge(data,now);
  if (!data.target.enabled || data.arrivedAt || data.ambiguous || data.stoppedOnGround ||
      data.phase==Phase::Expired || !data.hasPosition || age==UINT32_MAX ||
      (data.position.hasGround && data.position.onGround) ||
      !data.position.hasTrack || !data.position.hasSpeed ||
      !isfinite(data.position.speedKt) || !isfinite(data.position.trackDeg) ||
      data.position.speedKt<50 || data.position.speedKt>750) return result;
  const double r=0.0174532925199433;
  const double lat=data.position.latitude*r,lon=data.position.longitude*r,bearing=data.position.trackDeg*r;
  const uint32_t seconds=age;
  const double distance=data.position.speedKt*1.852*seconds/3600.0/6371.0;
  const double latitude=asin(fmax(-1.0,fmin(1.0,sin(lat)*cos(distance)+cos(lat)*sin(distance)*cos(bearing))));
  const double longitude=lon+atan2(sin(bearing)*sin(distance)*cos(lat),cos(distance)-sin(lat)*sin(latitude));
  result.position.latitude=latitude/r;
  result.position.longitude=fmod(longitude/r+540,360)-180;
  if (seconds>0 && distance<3.1415) result.position.trackDeg=fmod(cityBearing(result.position.latitude,result.position.longitude,data.position.latitude,data.position.longitude)+180,360);
  result.estimated=age>0;
  // Qualitative confidence based on report age, not a claimed error radius.
  result.approximation=age>3600 ? 3 : age>900 ? 2 : 1;
  // Ease corrections over 15 seconds without changing the received observation.
  const uint32_t elapsed=now-data.receivedMs;
  if (data.hasCorrection && elapsed<15000) {
    const float t=elapsed/15000.0f;
    SphereVector blend;
    if (sphereInterpolate(sphereVector(data.correctionLat,data.correctionLon),
        sphereVector(result.position.latitude,result.position.longitude),1-(1-t)*(1-t),blend)) {
      result.position.latitude=asin(fmax(-1.0,fmin(1.0,static_cast<double>(blend.z))))/r;
      result.position.longitude=atan2(blend.y,blend.x)/r;
      result.estimated=true;
    }
  }
  return result;
}
inline uint32_t lastAltitudeAge(const Snapshot& data,uint32_t now) {
  if (!data.hasLastAltitude) return UINT32_MAX;
  const uint32_t elapsed=(now-data.lastAltitudeReceivedMs)/1000;
  return elapsed>UINT32_MAX-data.lastAltitudeAgeSec ? UINT32_MAX : elapsed+data.lastAltitudeAgeSec;
}
inline const char* sourceUrl(Source source) {
  if (source==Source::AdsbLol) return "https://adsb.lol/";
  return source==Source::Airframes ? "https://airframes.io/" : source==Source::AvioAdsc ? "https://avioadsb.org/" : "https://adsb.fi/";
}
inline Phase phase(const Snapshot& data,uint32_t epoch,uint32_t now) {
  if (data.arrivedAt) return Phase::Arrived;
  if (!data.target.enabled) return Phase::Disabled;
  if (epoch<1700000000) return Phase::ClockWaiting;
  const uint32_t start=dateEpoch(data.target.date);
  if (epoch<start) return Phase::Scheduled;
  // The departure date identifies a journey, not a midnight stop timer.
  // Discovery gets a next-day recovery window; its decoder still requires a
  // report from the configured departure day. An exact Airframes instance can
  // continue past that window while its reports remain less than a day old.
  if (epoch>=start+172800U &&
      (!data.hex[0] || !data.airframesFlightId || !data.lastReportEpoch ||
       (epoch>=data.lastReportEpoch && epoch-data.lastReportEpoch>=86400U))) return Phase::Expired;
  if (data.ambiguous) return Phase::Ambiguous;
  if (data.hasPosition) {
    if (positionAge(data,now)>90 || data.failed) return Phase::Stale;
    return data.position.hasGround && data.position.onGround ? Phase::Ground : Phase::Live;
  }
  if (data.failed) return Phase::Error;
  return data.noPositionReported ? Phase::NoPosition : Phase::Waiting;
}
inline const char* phaseLabel(Phase value) {
  switch (value) {
    case Phase::Disabled: return "FOLLOW MODE OFF";
    case Phase::ClockWaiting: return "WAITING FOR CLOCK";
    case Phase::Scheduled: return "FLIGHT DAY AHEAD";
    case Phase::Waiting: return "LOOKING FOR FLIGHT";
    case Phase::NoPosition: return "NO POSITION AVAILABLE";
    case Phase::Live: return "LIVE POSITION";
    case Phase::Ground: return "ON GROUND";
    case Phase::Stale: return "LAST KNOWN POSITION";
    case Phase::Ambiguous: return "MULTIPLE MATCHES";
    case Phase::Error: return "DATA UNAVAILABLE";
    case Phase::Expired: return "TRACKING WINDOW ENDED";
    case Phase::Arrived: return "FLIGHT ARRIVED";
  }
  return "";
}
inline void acceptPosition(Snapshot& data,const Position& position,const char* hex,uint32_t now,bool keepOldTrail=false) {
  const auto previous=displayPosition(data,now);
  const bool correction=data.hasPosition && !data.ambiguous &&
    position.ageSec<=900 && (!position.hasGround || !position.onGround) &&
    cityDistanceKm(previous.position.latitude,previous.position.longitude,position.latitude,position.longitude)<200;
  data.hasCorrection=correction;
  if (correction) { data.correctionLat=previous.position.latitude; data.correctionLon=previous.position.longitude; }
  data.hasPosition=true; data.ambiguous=false; data.failed=false;
  data.noPositionReported=false;
  data.position=position; data.receivedMs=now;
  if (position.hasAltitude && position.ageSec!=UINT32_MAX && position.ageSec<=lastAltitudeAge(data,now)) {
    data.hasLastAltitude=true; data.lastAltitudeFt=position.altitudeFt;
    data.lastAltitudeAgeSec=position.ageSec; data.lastAltitudeReceivedMs=now;
  }
  snprintf(data.hex,sizeof(data.hex),"%s",hex);
  if (position.ageSec==UINT32_MAX) return;
  if (position.ageSec<=90 && position.hasGround && !position.onGround) data.airborneSeen=true;
  if (position.ageSec<=90 && position.hasGround && position.onGround && data.airborneSeen) data.stoppedOnGround=true;
  if (position.ageSec>90 && !keepOldTrail) return;
  if (data.trailCount) {
    const auto& last=data.trail[data.trailCount-1];
    if (fabs(last.latitude-position.latitude)<0.0001 && fabs(last.longitude-position.longitude)<0.0001) return;
  }
  if (data.trailCount==64) { memmove(data.trail,data.trail+1,63*sizeof(TrailPoint)); --data.trailCount; }
  auto& point=data.trail[data.trailCount++];
  point.latitude=position.latitude; point.longitude=position.longitude;
}

inline bool acarsIdentifier(const char* commercial,bool padded,char* output,size_t size) {
  char normalized[9] {};
  normalizeIdentifier(commercial,normalized,sizeof(normalized));
  if (!identifierValid(normalized) || strlen(normalized)<3 ||
      (normalized[0]>='0' && normalized[0]<='9' && normalized[1]>='0' && normalized[1]<='9')) return false;
  unsigned i=2,digits=0,value=0;
  while (normalized[i]>='0' && normalized[i]<='9') { value=value*10+normalized[i++]-'0'; ++digits; }
  if (!digits || digits>4) return false;
  const int count=snprintf(output,size,padded ? "%c%c%04u%s" : "%c%c%u%s",normalized[0],normalized[1],value,normalized+i);
  return count>0 && static_cast<size_t>(count)<size;
}
inline bool needsOceanicLookup(const Snapshot& data,uint32_t now) {
  if (!data.callsign[0] || positionAge(data,now)<=90) return false;
  if (data.hex[0]) return true;
  char identifier[9] {};
  return data.noPositionReported && acarsIdentifier(data.commercialFlight,true,identifier,sizeof(identifier));
}

// Shared, wrap-safe polling policy. Configuration changes cannot bypass a 429.
struct PollSchedule {
  uint32_t lastMs {}, intervalMs {15000};
  uint8_t failures {};
  bool attempted {};
  bool due(uint32_t now) const { return !attempted || now-lastMs>=intervalMs; }
  void success(uint32_t now,bool found) { attempted=true; lastMs=now; failures=0; intervalMs=found ? 15000 : 60000; }
  void failure(uint32_t now,uint32_t retryAfterSec=0) {
    attempted=true; lastMs=now;
    if (failures<5) ++failures;
    intervalMs=60000U*(1U<<(failures-1));
    if (intervalMs>900000U) intervalMs=900000U;
    const uint32_t retryMs=(retryAfterSec>86400 ? 86400 : retryAfterSec)*1000U;
    if (retryMs>intervalMs) intervalMs=retryMs;
  }
};

// AvioADSB anonymous allowance is 100/day per network. Reserve 20 requests,
// use no more than one per 15 minutes, and persist this budget across reboots.
struct OceanicBudget {
  uint32_t day {}, used {}, lastEpoch {}, blockedUntil {};
  bool due(uint32_t epoch) const {
    return epoch>=1700000000 && epoch>=blockedUntil &&
      (epoch/86400!=day || used<80) && (!lastEpoch || (epoch>=lastEpoch && epoch-lastEpoch>=900));
  }
  void consume(uint32_t epoch) {
    if (day!=epoch/86400) { day=epoch/86400; used=0; }
    ++used; lastEpoch=epoch;
  }
  void block(uint32_t epoch,uint32_t seconds) {
    blockedUntil=epoch+(seconds>86400 ? 86400 : seconds);
  }
};
} }
