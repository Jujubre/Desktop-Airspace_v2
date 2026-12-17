#pragma once
#include "BriefingFormat.h"
#include <ArduinoJson.h>
#include <limits>
namespace micro_radar { namespace briefing {
inline bool point(JsonVariantConst v,double& lat,double& lon) {
  if(!v["lat"].is<double>()||!v["lon"].is<double>())return false;
  lat=v["lat"].as<double>();lon=v["lon"].as<double>();return coordinate(lat,lon);
}
inline double ringDistance(JsonArrayConst ring,double lat,double lon,bool area,bool& valid) {
  valid=false;double firstLat=0,firstLon=0,lastLat=0,lastLon=0,lastX=0,lastY=0;
  double best=1e10;bool inside=false;unsigned count=0;
  auto edge=[&](double aLat,double aLon,double bLat,double bLon,double x,double y,double u,double v) {
    best=std::min(best,segmentDistance(lat,lon,aLat,aLon,bLat,bLon));
    if((y>0)!=(v>0) && 0<(u-x)*(-y)/(v-y)+x)inside=!inside;
  };
  for(JsonVariantConst p:ring) {
    double a,b;if(!point(p,a,b))return 1e10;
    double x=longitudeDelta(b-lon),y=a-lat;
    if(!count){firstLat=a;firstLon=b;}
    else {
      while(x-lastX>180)x-=360;
      while(x-lastX< -180)x+=360;
      edge(lastLat,lastLon,a,b,lastX,lastY,x,y);
    }
    best=std::min(best,angularDistance(lat,lon,a,b)*kEarthNm);
    lastLat=a;lastLon=b;lastX=x;lastY=y;++count;
  }
  if(count<(area?3U:2U))return 1e10;
  if(area) {
    double x=longitudeDelta(firstLon-lon);
    while(x-lastX>180)x-=360;
    while(x-lastX< -180)x+=360;
    edge(lastLat,lastLon,firstLat,firstLon,lastX,lastY,x,firstLat-lat);
    if(inside)best=0;
  }
  valid=true;return best;
}
inline double geometryDistance(JsonArrayConst coords,double lat,double lon,bool area,bool& valid) {
  valid=false;if(coords.isNull()||coords.size()==0)return 1e10;
  if(coords[0].is<JsonObjectConst>())return ringDistance(coords,lat,lon,area,valid);
  double best=1e10;
  for(JsonVariantConst ring:coords) {
    bool ok=false;double d=ringDistance(ring.as<JsonArrayConst>(),lat,lon,area,ok);
    if(!ok){valid=false;return 1e10;}
    valid=true;best=std::min(best,d);
  }
  return best;
}
inline bool preferred(const BriefingReport& a,const BriefingReport& b,bool sigmet) {
  if(a.urgent!=b.urgent)return a.urgent;
  if(sigmet) {
    if(a.inside!=b.inside)return a.inside;
    if(fabs(a.distanceNm-b.distanceNm)>.1)return a.distanceNm<b.distanceNm;
    return a.severity>b.severity;
  }
  return a.observedAt>b.observedAt;
}
inline void retain(BriefingProduct& out,const BriefingReport& report,bool sigmet) {
  for(unsigned i=0;i<out.count;++i)if(!strcmp(out.reports[i].id,report.id))return;
  ++out.total;
  unsigned i=0;while(i<out.count&&!preferred(report,out.reports[i],sigmet))++i;
  if(i>=kBriefingReportLimit)return;
  if(out.count<kBriefingReportLimit)++out.count;
  for(unsigned j=out.count-1;j>i;--j)out.reports[j]=out.reports[j-1];
  out.reports[i]=report;
}
inline void rawText(BriefingReport& out,const char* raw) {
  if(!raw)raw="";
  out.truncated=strlen(raw)>=sizeof(out.raw);snprintf(out.raw,sizeof(out.raw),"%s",raw);
}
inline void pireps(JsonArrayConst rows,double lat,double lon,uint32_t now,BriefingProduct& out,void (*pause)()=nullptr) {
  if(rows.size()>=400)out.limited=true;
  for(JsonVariantConst row:rows) {
    if(pause)pause();
    double a,b;if(!point(row,a,b)||!row["obsTime"].is<uint32_t>()){++out.skipped;continue;}
    BriefingReport r;r.observedAt=row["obsTime"].as<uint32_t>();
    if(!current(r,false,now))continue;
    r.distanceNm=angularDistance(lat,lon,a,b)*kEarthNm;
    if(r.distanceNm>kBriefingRadiusNm)continue;
    r.bearingDeg=fmod(bearing(lat,lon,a,b)/kRadians+360,360);
    const char* type=row["pirepType"]|"PIREP";
    r.urgent=strstr(type,"Urgent")||strstr(type,"URGENT");
    const char *tb=row["tbInt1"]|"",*ice=row["icgInt1"]|"";
    const bool secondTb=intensity(row["tbInt2"]|"")>intensity(tb),secondIce=intensity(row["icgInt2"]|"")>intensity(ice);
    if(secondTb)tb=row["tbInt2"]|"";
    if(secondIce)ice=row["icgInt2"]|"";
    const bool icing=intensity(ice)>intensity(tb);
    r.hazard=icing?BriefingHazard::Icing:tb[0]?BriefingHazard::Turbulence:ice[0]?BriefingHazard::Icing:BriefingHazard::Other;
    r.severity=std::max(intensity(tb),intensity(ice));setTitle(r);
    if(!r.severity && (strstr(tb,"NEG")||strstr(ice,"NEG")))snprintf(r.title,sizeof(r.title),"No %s reported",hazardName(r.hazard));
    snprintf(r.detail,sizeof(r.detail),"%s / %s%s%s",type,row["acType"]|"Unknown aircraft",tb[0]?" / TURB ":"",tb);
    if(ice[0]){const auto n=strlen(r.detail);snprintf(r.detail+n,sizeof(r.detail)-n," / ICE %s",ice);}
    const int level=row["fltLvl"].as<int>();const char* phase=row["fltLvlType"]|"";
    if(level>0&&level<1000)snprintf(r.altitude,sizeof(r.altitude),"FL%03d",level);
    else snprintf(r.altitude,sizeof(r.altitude),"%s",!strcmp(phase,"GRND")?"GROUND":!strcmp(phase,"DURD")?"DESCENDING":!strcmp(phase,"DURC")?"CLIMBING":"ALT UNKNOWN");
    const char *base=icing?(secondIce?"icgBas2":"icgBas1"):(secondTb?"tbBas2":"tbBas1"),*top=icing?(secondIce?"icgTop2":"icgTop1"):(secondTb?"tbTop2":"tbTop1");
    if(row[base].is<double>()&&row[top].is<double>()&&row[base].as<int>()>=0&&row[top].as<int>()>=row[base].as<int>()&&row[top].as<int>()<1000)
      snprintf(r.altitude,sizeof(r.altitude),"%d-%d FT",row[base].as<int>()*100,row[top].as<int>()*100);
    rawText(r,row["rawOb"]|"");
    // The raw report disambiguates multiple reports at the same location/time.
    uint32_t h=2166136261U;for(const char* p=r.raw;*p;++p)h=(h^static_cast<uint8_t>(*p))*16777619U;
    snprintf(r.id,sizeof(r.id),"%lu-%08lx",static_cast<unsigned long>(r.observedAt),static_cast<unsigned long>(h));
    retain(out,r,false);
  }
}
inline void sigmets(JsonArrayConst rows,double lat,double lon,uint32_t now,BriefingProduct& out,void (*pause)()=nullptr) {
  if(rows.size()>=400)out.limited=true;
  for(JsonVariantConst row:rows) {
    if(pause)pause();
    if(!row["validTimeFrom"].is<uint32_t>()||!row["validTimeTo"].is<uint32_t>()){++out.skipped;continue;}
    BriefingReport r;r.from=row["validTimeFrom"].as<uint32_t>();r.to=row["validTimeTo"].as<uint32_t>();
    const char* raw=row["rawSigmet"]|"";
    if(r.to<=r.from || !current(r,true,now)||strstr(raw," CNL")||strstr(raw," CANCEL"))continue;
    bool valid=false;r.distanceNm=geometryDistance(row["coords"].as<JsonArrayConst>(),lat,lon,strcmp(row["geom"]|"AREA","LINE")!=0,valid);
    if(!valid){++out.skipped;continue;}
    if(r.distanceNm>kBriefingRadiusNm)continue;
    r.inside=r.distanceNm<.01f;
    const char* hazard=row["hazard"]|"";
    r.hazard=!strcmp(hazard,"TURB")?BriefingHazard::Turbulence:!strcmp(hazard,"ICE")?BriefingHazard::Icing:
      (!strcmp(hazard,"TS")||!strcmp(hazard,"CONV"))?BriefingHazard::Thunderstorm:!strcmp(hazard,"MTW")?BriefingHazard::MountainWave:
      !strcmp(hazard,"VA")?BriefingHazard::Ash:!strcmp(hazard,"TC")?BriefingHazard::Cyclone:!strcmp(hazard,"DS")?BriefingHazard::Dust:!strcmp(hazard,"SS")?BriefingHazard::Sand:BriefingHazard::Other;
    r.severity=intensity(row["qualifier"]|"");setTitle(r);
    snprintf(r.id,sizeof(r.id),"%s %s",row["firId"]|"",row["seriesId"]|"");
    snprintf(r.detail,sizeof(r.detail),"%s / %s",r.id,row["sigmetType"]|"SIGMET");
    if(row["base"].is<int>()&&row["top"].is<int>()&&row["base"].as<int>()>=0&&row["top"].as<int>()>=row["base"].as<int>()) {
      if(!row["base"].as<int>())snprintf(r.altitude,sizeof(r.altitude),"SFC-%d FT",row["top"].as<int>());
      else snprintf(r.altitude,sizeof(r.altitude),"%d-%d FT",row["base"].as<int>(),row["top"].as<int>());
    }else snprintf(r.altitude,sizeof(r.altitude),"ALT UNKNOWN");
    rawText(r,raw);retain(out,r,true);
  }
}
} }
