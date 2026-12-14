#pragma once
#include "WeatherFormat.h"
#include "geo/Geo.h"
#include <ArduinoJson.h>
namespace micro_radar { namespace weather {
inline bool copyReport(char* out, size_t size, const char* raw) {
  if (!raw) raw = "";
  snprintf(out,size,"%s",raw);
  return strlen(raw) >= size;
}
inline const char* cloudCover(JsonVariantConst data) {
  const char* result = data["cover"] | "";
  unsigned rank = 0;
  for (JsonObjectConst cloud : data["clouds"].as<JsonArrayConst>()) {
    const char* cover = cloud["cover"] | "";
    const unsigned priority = !strcmp(cover,"VV") ? 5 : !strcmp(cover,"OVC") ? 4 : !strcmp(cover,"BKN") ? 3 : !strcmp(cover,"SCT") ? 2 : 1;
    if (priority > rank) { result=cover; rank=priority; }
  }
  return result;
}
inline void conditions(JsonVariantConst row, WeatherConditions& out) {
  out = {};
  const char* cover = cloudCover(row);
  out.icon = describe(row["wxString"] | "", cover, out.description, sizeof(out.description));
  const char* category = row["fltCat"] | "";
  snprintf(out.category,sizeof(out.category),"%s",category);
  if (!row["wspd"].isNull()) {
    char direction[8] {};
    if (row["wdir"].is<const char*>()) snprintf(direction,sizeof(direction),"%s",row["wdir"].as<const char*>());
    else if (!row["wdir"].isNull()) snprintf(direction,sizeof(direction),"%03d",row["wdir"].as<int>());
    else snprintf(direction,sizeof(direction),"---");
    if (row["wspd"].as<int>() == 0) snprintf(out.wind,sizeof(out.wind),"Calm");
    else if (!row["wgst"].isNull()) snprintf(out.wind,sizeof(out.wind),"%s/%dG%d kt",direction,row["wspd"].as<int>(),row["wgst"].as<int>());
    else snprintf(out.wind,sizeof(out.wind),"%s/%d kt",direction,row["wspd"].as<int>());
  } else snprintf(out.wind,sizeof(out.wind),"Not reported");
  if (row["visib"].is<const char*>() && row["visib"].as<const char*>()[0]) snprintf(out.visibility,sizeof(out.visibility),"%s sm",row["visib"].as<const char*>());
  else if (row["visib"].is<double>()) snprintf(out.visibility,sizeof(out.visibility),"%.1f sm",row["visib"].as<double>());
  else snprintf(out.visibility,sizeof(out.visibility),"Not reported");
  int ceiling = -1;
  bool missingCeiling = false;
  for (JsonObjectConst cloud : row["clouds"].as<JsonArrayConst>()) {
    const char* code = cloud["cover"] | "";
    if (!strcmp(code,"BKN") || !strcmp(code,"OVC") || !strcmp(code,"VV")) {
      if (cloud["base"].isNull()) missingCeiling=true;
      else if (ceiling < 0 || cloud["base"].as<int>() < ceiling) ceiling=cloud["base"].as<int>();
    }
  }
  if (!row["vertVis"].isNull()) { ceiling=row["vertVis"].as<int>(); missingCeiling=false; }
  const bool clearCeiling=!strcmp(cover,"FEW") || !strcmp(cover,"SCT") || !strcmp(cover,"CLR") ||
    !strcmp(cover,"SKC") || !strcmp(cover,"NSC") || !strcmp(cover,"NCD") || !strcmp(cover,"CAVOK");
  if (missingCeiling) snprintf(out.ceiling,sizeof(out.ceiling),"Not reported");
  else if (ceiling >= 0) snprintf(out.ceiling,sizeof(out.ceiling),"%d ft",ceiling);
  else snprintf(out.ceiling,sizeof(out.ceiling),"%s",clearCeiling ? "No ceiling" : "Not reported");
  deriveFlightCategory(out);
}
inline bool stationDistance(JsonVariantConst row, double lat, double lon, double* distance) {
  const char* id=row["icaoId"] | "";
  if (strlen(id)<3 || strlen(id)>7 || row["lat"].isNull() || row["lon"].isNull()) return false;
  const double stationLat=row["lat"].as<double>(), stationLon=row["lon"].as<double>();
  if (!std::isfinite(stationLat) || !std::isfinite(stationLon) || fabs(stationLat)>90 || fabs(stationLon)>180) return false;
  *distance=geo::distanceNm({lat,lon},{stationLat,stationLon});
  return *distance<=150;
}
inline void selectMetar(JsonArrayConst rows, double lat, double lon, WeatherSnapshot& out) {
  for (JsonVariantConst row: rows) {
    double distance;
    if (!stationDistance(row,lat,lon,&distance) || !row["rawOb"].is<const char*>() || !row["obsTime"].is<uint32_t>()) continue;
    const uint32_t observed=row["obsTime"].as<uint32_t>();
    // Old observations must not win simply because their station is closer.
    if (out.referenceEpoch && (observed>out.referenceEpoch+600 || out.referenceEpoch>observed+3*3600)) continue;
    if (out.hasMetar && (distance>out.metarDistanceNm+0.01 ||
        (fabs(distance-out.metarDistanceNm)<=0.01 && observed<=out.observedAt))) continue;
    out.hasMetar=true;
    out.metarDistanceNm=distance; out.observedAt=observed;
    snprintf(out.metarStation,sizeof(out.metarStation),"%s",row["icaoId"].as<const char*>());
    out.metarTruncated=copyReport(out.rawMetar,sizeof(out.rawMetar),row["rawOb"].as<const char*>());
    if (!row["temp"].isNull()) snprintf(out.temperature,sizeof(out.temperature),"%.0f C",row["temp"].as<double>());
    else snprintf(out.temperature,sizeof(out.temperature),"-- C");
    conditions(row,out.current);
  }
}
inline void selectTaf(JsonArrayConst rows, double lat, double lon, WeatherSnapshot& out) {
  for (JsonVariantConst row: rows) {
    double distance;
    if (!stationDistance(row,lat,lon,&distance) || !row["rawTAF"].is<const char*>() ||
        !row["validTimeFrom"].is<uint32_t>() || !row["validTimeTo"].is<uint32_t>()) continue;
    const uint32_t from=row["validTimeFrom"].as<uint32_t>(), to=row["validTimeTo"].as<uint32_t>();
    if (to<=from || (out.referenceEpoch && (to<=out.referenceEpoch || from>out.referenceEpoch+6*3600))) continue;
    if (out.hasTaf && (distance>out.tafDistanceNm+0.01 ||
        (fabs(distance-out.tafDistanceNm)<=0.01 && to<=out.tafTo))) continue;
    out.hasTaf=true; out.tafDistanceNm=distance; out.tafFrom=from; out.tafTo=to;
    // Issue time is ISO text in the API. Validity is always represented by UTC epochs.
    out.tafTruncated=copyReport(out.rawTaf,sizeof(out.rawTaf),row["rawTAF"].as<const char*>());
    snprintf(out.tafStation,sizeof(out.tafStation),"%s",row["icaoId"].as<const char*>());
    out.forecastCount=0;
    WeatherConditions prevailing {};
    char prevailingWx[40] {}, prevailingCover[8] {};
    for (JsonVariantConst fcst : row["fcsts"].as<JsonArrayConst>()) {
      const uint32_t start=fcst["timeFrom"] | 0U, end=fcst["timeTo"] | 0U;
      if (!start || end<=start || (out.referenceEpoch && end<=out.referenceEpoch)) continue;
      if (out.forecastCount>=kWeatherForecastLimit) break;
      auto& period=out.forecasts[out.forecastCount++];
      period={}; period.from=start; period.to=end;
      const char* change=fcst["fcstChange"] | "";
      if (!strcmp(change,"PROB") || !fcst["probability"].isNull())
        snprintf(period.change,sizeof(period.change),"PROB%d",fcst["probability"] | 0);
      else snprintf(period.change,sizeof(period.change),"%s",change[0] ? change : "BASE");
      conditions(fcst,period.conditions);
      const bool cloudReported=fcst["clouds"].as<JsonArrayConst>().size()>0;
      const bool completeGroup=!change[0] || !strcmp(change,"FM");
      const char* wx=fcst["wxString"].isNull() ? (completeGroup ? "" : prevailingWx) : fcst["wxString"].as<const char*>();
      const char* cover=cloudReported ? cloudCover(fcst) : completeGroup ? "" : prevailingCover;
      period.conditions.icon=describe(wx,cover,period.conditions.description,sizeof(period.conditions.description));
      if (!completeGroup && fcst["wspd"].isNull()) memcpy(period.conditions.wind,prevailing.wind,sizeof(prevailing.wind));
      if (!completeGroup && (fcst["visib"].isNull() || (fcst["visib"].is<const char*>() && !fcst["visib"].as<const char*>()[0])))
        memcpy(period.conditions.visibility,prevailing.visibility,sizeof(prevailing.visibility));
      if (!completeGroup && !cloudReported && fcst["vertVis"].isNull())
        memcpy(period.conditions.ceiling,prevailing.ceiling,sizeof(prevailing.ceiling));
      deriveFlightCategory(period.conditions);
      if (strcmp(change,"TEMPO") && strcmp(change,"PROB") && fcst["probability"].isNull()) {
        // Temporary/probabilistic groups overlay the prevailing forecast.
        // Their omitted fields inherit it, but they do not replace it.
        prevailing=period.conditions;
        if (wx!=prevailingWx) snprintf(prevailingWx,sizeof(prevailingWx),"%s",wx ? wx : "");
        if (cover!=prevailingCover) snprintf(prevailingCover,sizeof(prevailingCover),"%s",cover);
      }
    }
    std::stable_sort(out.forecasts,out.forecasts+out.forecastCount,[](const WeatherForecast& a,const WeatherForecast& b){return a.from<b.from;});
  }
}
} }
