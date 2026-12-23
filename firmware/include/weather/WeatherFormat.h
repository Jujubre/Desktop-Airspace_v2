#pragma once
#include "WeatherData.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <time.h>

namespace micro_radar { namespace weather {
inline bool contains(const char* text, const char* token) { return text && strstr(text, token); }
inline WeatherIcon describe(const char* wx, const char* cover, char* out, size_t size) {
  WeatherIcon icon = WeatherIcon::Unknown;
  const char* text = "Conditions unavailable";
  if (contains(wx, "TS")) { icon = WeatherIcon::Thunderstorm; text = "Thunderstorms"; }
  else if (contains(wx, "FZRA") || contains(wx, "FZDZ")) { icon = WeatherIcon::FreezingRain; text = "Freezing rain"; }
  else if (contains(wx, "SN") || contains(wx, "SG") || contains(wx, "PL")) {
    icon = WeatherIcon::Snow;
    text = contains(wx, "RA") ? "Rain and snow" : contains(wx, "-") ? "Light snow" : contains(wx, "+") ? "Heavy snow" : "Snow";
  } else if (contains(wx, "RA") || contains(wx, "DZ") || contains(wx, "SH")) {
    icon = WeatherIcon::Rain;
    text = contains(wx, "-") ? "Light rain" : contains(wx, "+") ? "Heavy rain" : "Rain";
  } else if (contains(wx, "FG") || contains(wx, "BR") || contains(wx, "HZ") || contains(wx, "FU") || contains(wx, "DU") || contains(wx, "SA")) {
    icon = WeatherIcon::Fog;
    text = contains(wx, "FG") ? "Fog" : contains(wx, "BR") ? "Mist" : contains(wx, "FU") ? "Smoke" : "Haze / dust";
  } else if (cover && (!strcmp(cover, "OVC") || !strcmp(cover, "VV") || !strcmp(cover, "BKN"))) {
    icon = WeatherIcon::Cloudy; text = !strcmp(cover, "BKN") ? "Mostly cloudy" : "Overcast";
  } else if (cover && (!strcmp(cover, "FEW") || !strcmp(cover, "SCT"))) {
    icon = WeatherIcon::PartlyCloudy; text = !strcmp(cover, "FEW") ? "Mostly clear" : "Partly cloudy";
  } else if (cover && (!strcmp(cover, "CLR") || !strcmp(cover, "SKC") || !strcmp(cover, "CAVOK") || !strcmp(cover, "NSC") || !strcmp(cover, "NCD"))) {
    icon = WeatherIcon::Clear; text = "Clear sky";
  }
  snprintf(out, size, "%s", text);
  return icon;
}
inline void utcTime(uint32_t epoch, char* out, size_t size, bool day = false) {
  if (!epoch) { snprintf(out, size, "--:--Z"); return; }
  const time_t seconds = epoch;
  struct tm utc {};
  gmtime_r(&seconds, &utc);
  if (day) snprintf(out, size, "%02d/%02d %02d:%02dZ", utc.tm_mday, utc.tm_mon+1, utc.tm_hour, utc.tm_min);
  else snprintf(out, size, "%02d:%02dZ", utc.tm_hour, utc.tm_min);
}
inline void localWeatherTime(uint32_t epoch,char* out,size_t size,bool day=false) {
  if (!epoch) { snprintf(out,size,"--:--"); return; }
  const time_t seconds=epoch; struct tm local {};
  localtime_r(&seconds,&local);
  strftime(out,size,day ? "%d/%m %H:%M %Z" : "%H:%M %Z",&local);
}
inline uint32_t httpDate(const char* date) {
  int day, year, h, m, s; char month[4] {};
  if (!date || sscanf(date, "%*3s, %d %3s %d %d:%d:%d", &day, month, &year, &h, &m, &s) != 6) return 0;
  const char* names = "JanFebMarAprMayJunJulAugSepOctNovDec";
  const char* found = strstr(names, month);
  if (!found || (found - names) % 3 || year < 2020 || year > 2100 || day < 1 || day > 31 || h < 0 || h > 23 || m < 0 || m > 59 || s < 0 || s > 60) return 0;
  const unsigned mon = (found - names) / 3 + 1;
  year -= mon <= 2;
  const int era = year / 400;
  const unsigned yoe = year - era * 400;
  const unsigned doy = (153 * (mon > 2 ? mon - 3 : mon + 9) + 2) / 5 + day - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  const int64_t days = era * 146097LL + doe - 719468;
  return static_cast<uint32_t>(days * 86400 + h * 3600 + m * 60 + s);
}
inline uint32_t currentEpoch(const WeatherSnapshot& data, uint32_t nowMs) {
  return data.referenceEpoch ? data.referenceEpoch + (nowMs - data.receivedMs) / 1000 : 0;
}
enum class ReportInk : uint8_t { Text, Time, Wind, Visibility, Ceiling, Weather, Pressure, Temperature, Change, Remark };
inline bool tokenIs(const char* p,unsigned n,const char* word) { return strlen(word)==n && !strncmp(p,word,n); }
inline bool tokenStarts(const char* p,unsigned n,const char* prefix) { return n>=strlen(prefix) && !strncmp(p,prefix,strlen(prefix)); }
inline bool tokenEnds(const char* p,unsigned n,const char* suffix) { return n>=strlen(suffix) && !strncmp(p+n-strlen(suffix),suffix,strlen(suffix)); }
inline bool digits(const char* p,unsigned n) {
  if (!n) return false;
  for (unsigned i=0;i<n;++i) if (p[i]<'0' || p[i]>'9') return false;
  return true;
}
inline bool weatherToken(const char* p,unsigned n) {
  if (tokenIs(p,n,"NSW")) return true;
  if (n && (*p=='-' || *p=='+')) { ++p; --n; }
  if (n>=2 && p[0]=='V' && p[1]=='C') { p+=2; n-=2; }
  if (!n || n%2) return false;
  const char* const codes[]={"MI","PR","BC","DR","BL","SH","TS","FZ","DZ","RA","SN","SG","IC","PL","GR","GS","UP","BR","FG","FU","VA","DU","SA","HZ","PY","PO","SQ","FC","SS","DS"};
  for (unsigned i=0;i<n;i+=2) {
    bool found=false;
    for (auto code:codes) if (p[i]==code[0] && p[i+1]==code[1]) { found=true; break; }
    if (!found) return false;
  }
  return true;
}
inline ReportInk reportInk(const char* p,unsigned n,const char* next,bool remarks) {
  if (remarks || tokenIs(p,n,"RMK")) return ReportInk::Remark;
  if (tokenIs(p,n,"TEMPO") || tokenIs(p,n,"BECMG") || tokenStarts(p,n,"PROB") || (tokenStarts(p,n,"FM") && n>=8 && digits(p+2,n-2))) return ReportInk::Change;
  if ((n==7 && p[6]=='Z' && digits(p,6)) || (n==9 && p[4]=='/' && digits(p,4) && digits(p+5,4))) return ReportInk::Time;
  if (tokenEnds(p,n,"KT") || tokenEnds(p,n,"MPS") || tokenEnds(p,n,"KMH") || (n==7 && p[3]=='V' && digits(p,3) && digits(p+4,3))) return ReportInk::Wind;
  if (tokenEnds(p,n,"SM") || (n==4 && digits(p,n)) || tokenIs(p,n,"CAVOK") || (n>4 && p[0]=='R' && p[1]>='0' && p[1]<='9' && memchr(p,'/',n))) return ReportInk::Visibility;
  // A whole-mile part of "1 1/2SM" belongs to the visibility group too.
  if (n<=2 && digits(p,n) && next) {
    while (*next==' ' || *next=='\t' || *next=='\r' || *next=='\n') ++next;
    unsigned count=0; while (next[count] && next[count]!=' ' && next[count]!='\t' && next[count]!='\r' && next[count]!='\n') ++count;
    if (tokenEnds(next,count,"SM")) return ReportInk::Visibility;
  }
  if (tokenStarts(p,n,"FEW") || tokenStarts(p,n,"SCT") || tokenStarts(p,n,"BKN") || tokenStarts(p,n,"OVC") || tokenStarts(p,n,"VV") || tokenIs(p,n,"CLR") || tokenIs(p,n,"SKC") || tokenIs(p,n,"NSC") || tokenIs(p,n,"NCD")) return ReportInk::Ceiling;
  if ((n==5 && (p[0]=='A' || p[0]=='Q') && digits(p+1,4)) || tokenStarts(p,n,"QNH")) return ReportInk::Pressure;
  if (memchr(p,'/',n) && (p[0]=='M' || (p[0]>='0' && p[0]<='9'))) return ReportInk::Temperature;
  if (weatherToken(p,n)) return ReportInk::Weather;
  return ReportInk::Text;
}
inline const char* compactMetric(const char* value,bool ceiling=false) {
  if (!value || !value[0] || !strcmp(value,"Not reported")) return "--";
  if (ceiling && !strcmp(value,"No ceiling")) return "NONE";
  return value;
}
inline void metricNumber(const char* value,char* out,size_t size,bool ceiling=false) {
  value=compactMetric(value,ceiling);
  size_t n=0;
  while (value[n] && value[n]!=' ' && n+1<size) { out[n]=value[n]; ++n; }
  out[n]=0;
}
inline void deriveFlightCategory(WeatherConditions& conditions) {
  // AWC ceiling/visibility categories; unknown inputs stay unclassified.
  if (conditions.category[0]) return;
  char* end=nullptr;
  const float visibility=strtof(conditions.visibility,&end);
  if (end==conditions.visibility || !std::isfinite(visibility) || visibility<0) return;
  float ceiling=100000;
  if (strcmp(conditions.ceiling,"No ceiling")) {
    ceiling=strtof(conditions.ceiling,&end);
    if (end==conditions.ceiling || !std::isfinite(ceiling) || ceiling<0) return;
  }
  const char* category=ceiling<500 || visibility<1 ? "LIFR" :
    ceiling<1000 || visibility<3 ? "IFR" :
    ceiling<=3000 || visibility<=5 ? "MVFR" : "VFR";
  snprintf(conditions.category,sizeof(conditions.category),"%s",category);
}
inline unsigned reportLines(const char* report,unsigned first,char lines[][27],unsigned maximum,ReportInk inks[][26]=nullptr) {
  unsigned row=0, used=0;
  char line[27] {};
  ReportInk rowInk[26] {};
  bool remarks=false, stationPending=true;
  const auto emit=[&]() {
    if (row>=first && row<first+maximum) {
      if (lines) memcpy(lines[row-first],line,sizeof(line));
      if (inks) memcpy(inks[row-first],rowInk,sizeof(rowInk));
    }
    ++row; used=0; memset(line,0,sizeof(line)); memset(rowInk,0,sizeof(rowInk));
  };
  const char* p=report ? report : "";
  while (*p) {
    while (*p==' ' || *p=='\r' || *p=='\n' || *p=='\t') ++p;
    if (!*p) break;
    const char* end=p;
    while (*end && *end!=' ' && *end!='\r' && *end!='\n' && *end!='\t') ++end;
    unsigned length=end-p;
    ReportInk ink=reportInk(p,length,end,remarks);
    if (stationPending && !tokenIs(p,length,"METAR") && !tokenIs(p,length,"SPECI") &&
        !tokenIs(p,length,"TAF") && !tokenIs(p,length,"AMD") && !tokenIs(p,length,"COR")) {
      if (length==4) ink=ReportInk::Text;
      stationPending=false;
    }
    if (tokenIs(p,length,"RMK")) remarks=true;
    if (used && used+1+length>26) emit();
    if (used) line[used++]=' ';
    while (length) {
      const unsigned take=std::min(length,26-used);
      memcpy(line+used,p,take);
      for (unsigned i=0;i<take;++i) rowInk[used+i]=ink;
      used+=take; p+=take; length-=take;
      if (used==26) emit();
    }
    p=end;
  }
  if (used) emit();
  return row;
}
inline uint8_t reportPages(const char* report) {
  return static_cast<uint8_t>(std::max(1U, (reportLines(report, 0, nullptr, 0) + 9) / 10));
}
constexpr int kReportTop = 128;
constexpr int kReportBottom = 388;
constexpr int kReportLineHeight = 25;
inline uint16_t reportMaxScroll(const char* report) {
  const int rows = reportLines(report, 0, nullptr, 0);
  const int height = rows ? (rows-1)*kReportLineHeight+15 : 0;
  return static_cast<uint16_t>(std::max(0, height-(kReportBottom-kReportTop)));
}
constexpr uint8_t kForecastCardsPerPage=2;
inline uint8_t forecastPages(const WeatherSnapshot& data, uint32_t now) {
  unsigned count=0;
  for (unsigned i=0;i<data.forecastCount && i<kWeatherForecastLimit;++i)
    if (!now || data.forecasts[i].to>now) ++count;
  return static_cast<uint8_t>(std::max(1U,(count+kForecastCardsPerPage-1)/kForecastCardsPerPage));
}
struct QueryBox { double south, west, north, east; };
inline unsigned queryBoxes(double lat, double lon, QueryBox boxes[2]) {
  constexpr double radians = 0.017453292519943295;
  constexpr double angularRadius = 150.0 / 3440.065;
  constexpr double latitudeSpan = angularRadius / radians;
  const double longitudeSpan = fabs(lat) + latitudeSpan >= 90 ? 180 :
    asin(std::min(1.0, sin(angularRadius) / cos(lat*radians))) / radians;
  const double south = std::max(-90.0, lat-latitudeSpan), north = std::min(90.0, lat+latitudeSpan);
  if (longitudeSpan == 180) { boxes[0] = {south,-180,north,180}; return 1; }
  if (lon-longitudeSpan < -180) {
    boxes[0] = {south,-180,north,lon+longitudeSpan};
    boxes[1] = {south,lon-longitudeSpan+360,north,180}; return 2;
  }
  if (lon+longitudeSpan > 180) {
    boxes[0] = {south,lon-longitudeSpan,north,180};
    boxes[1] = {south,-180,north,lon+longitudeSpan-360}; return 2;
  }
  boxes[0] = {south,lon-longitudeSpan,north,lon+longitudeSpan}; return 1;
}
} }  // namespace micro_radar::weather
