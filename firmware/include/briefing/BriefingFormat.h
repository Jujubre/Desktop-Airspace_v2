#pragma once
#include "BriefingData.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
namespace micro_radar { namespace briefing {
constexpr double kEarthNm=3440.065, kRadians=0.017453292519943295;
inline double longitudeDelta(double lon) { while(lon>180)lon-=360; while(lon< -180)lon+=360; return lon; }
inline bool coordinate(double lat,double lon) { return std::isfinite(lat)&&std::isfinite(lon)&&fabs(lat)<=90&&fabs(lon)<=540; }
inline double angularDistance(double lat,double lon,double otherLat,double otherLon) {
  const double a=(otherLat-lat)*kRadians,b=longitudeDelta(otherLon-lon)*kRadians;
  const double h=sin(a/2)*sin(a/2)+cos(lat*kRadians)*cos(otherLat*kRadians)*sin(b/2)*sin(b/2);
  return 2*atan2(sqrt(std::max(0.0,h)),sqrt(std::max(0.0,1-h)));
}
inline double bearing(double lat,double lon,double otherLat,double otherLon) {
  const double d=longitudeDelta(otherLon-lon)*kRadians;
  return atan2(sin(d)*cos(otherLat*kRadians),cos(lat*kRadians)*sin(otherLat*kRadians)-sin(lat*kRadians)*cos(otherLat*kRadians)*cos(d));
}
inline double segmentDistance(double lat,double lon,double aLat,double aLon,double bLat,double bLon) {
  const double d=angularDistance(aLat,aLon,lat,lon), length=angularDistance(aLat,aLon,bLat,bLon);
  if(length<1e-9)return d*kEarthNm;
  const double angle=bearing(aLat,aLon,lat,lon)-bearing(aLat,aLon,bLat,bLon);
  const double along=atan2(sin(d)*cos(angle),cos(d));
  if(along<0||along>length)return std::min(d,angularDistance(bLat,bLon,lat,lon))*kEarthNm;
  return fabs(asin(std::max(-1.0,std::min(1.0,sin(d)*sin(angle)))))*kEarthNm;
}
inline uint32_t currentEpoch(const BriefingSnapshot& data,uint32_t nowMs) {
  return data.referenceEpoch ? data.referenceEpoch+(nowMs-data.receivedMs)/1000 : 0;
}
inline bool current(const BriefingReport& report,bool sigmet,uint32_t now) {
  if(!now)return true;
  return sigmet ? report.to>now : report.observedAt<=now+600 && now<report.observedAt+kPirepLookbackSeconds;
}
inline unsigned visible(const BriefingProduct& product,bool sigmet,uint32_t now,uint8_t* indexes=nullptr) {
  unsigned count=0;
  for(unsigned i=0;i<product.count;++i)if(current(product.reports[i],sigmet,now)) {
    if(indexes)indexes[count]=i;
    ++count;
  }
  return count;
}
inline const char* compass(float degrees) {
  static const char* points[]={"N","NE","E","SE","S","SW","W","NW"};
  return points[static_cast<unsigned>((degrees+360+22.5)/45)%8];
}
inline unsigned pages(unsigned count) { return std::max(1U,(count+1)/2); }
inline bool due(const BriefingProduct& product,uint32_t lastAttempt,uint32_t now) {
  return !product.attempted || now-lastAttempt >= (product.failed?60000U:300000U);
}
inline void publish(BriefingProduct& target,const BriefingProduct& work,bool ok,uint32_t epoch) {
  if(ok){target=work;target.fetched=true;target.checkedAt=epoch;}
  target.attempted=true;target.loading=false;target.failed=!ok;
}
inline uint8_t intensity(const char* value) {
  if(strstr(value,"EXTM"))return 5;
  if(strstr(value,"SEV")||strstr(value,"HVY"))return 4;
  if(strstr(value,"MOD"))return 3;
  if(strstr(value,"LGT"))return 2;
  if(strstr(value,"TRC"))return 1;
  return 0;
}
inline const char* intensityName(uint8_t value) {
  static const char* values[]={"","Trace","Light","Moderate","Severe","Extreme"};
  return values[value<=5?value:0];
}
inline const char* hazardName(BriefingHazard hazard) {
  switch(hazard) {
    case BriefingHazard::Turbulence:return "turbulence";
    case BriefingHazard::Icing:return "icing";
    case BriefingHazard::Thunderstorm:return "Thunderstorms";
    case BriefingHazard::MountainWave:return "mountain wave";
    case BriefingHazard::Dust:return "Dust storm";
    case BriefingHazard::Sand:return "Sand storm";
    case BriefingHazard::Cyclone:return "Tropical cyclone";
    case BriefingHazard::Ash:return "Volcanic ash";
    default:return "Weather report";
  }
}
inline void setTitle(BriefingReport& report) {
  snprintf(report.title,sizeof(report.title),"%s%s%s",intensityName(report.severity),report.severity?" ":"",hazardName(report.hazard));
}
} }
