
bool weather_cache_valid = false;
uint32_t weather_cache_hash = 0;

void drawWeatherIcon(int x, int y, int size, micro_radar::WeatherIcon icon) {
  using micro_radar::WeatherIcon;
  const uint16_t sun=rgb565(255,204,83), cloud=rgb565(205,223,231);
  const uint16_t shadow=rgb565(115,151,174), blue=rgb565(85,179,255);
  const int r=max(4,size/6);
  if (icon==WeatherIcon::Clear || icon==WeatherIcon::PartlyCloudy) {
    const int sx=icon==WeatherIcon::Clear ? x : x-size/5, sy=icon==WeatherIcon::Clear ? y : y-size/6;
    drawFilledCircle(sx,sy,r,sun);
    for (int a=0;a<360;a+=45) {
      const float angle=a*0.01745329252f;
      drawLineAlpha(sx+cosf(angle)*(r+4),sy+sinf(angle)*(r+4),
                    sx+cosf(angle)*(r+size/7),sy+sinf(angle)*(r+size/7),sun,255);
    }
  }
  if (icon!=WeatherIcon::Clear) {
    const int cy=y-(icon==WeatherIcon::Rain || icon==WeatherIcon::Snow || icon==WeatherIcon::Thunderstorm ||
                       icon==WeatherIcon::FreezingRain || icon==WeatherIcon::Fog ? size/8 : 0);
    drawFilledCircle(x-size/5,cy+size/12,size/7,shadow);
    drawFilledCircle(x,cy-size/12,size/5,cloud);
    drawFilledCircle(x+size/5,cy+size/16,size/6,cloud);
    fillRoundRectAlpha(x-size/3,cy,size*2/3,size/5,max(2,size/12),cloud,255);
    if (icon==WeatherIcon::Rain || icon==WeatherIcon::FreezingRain) {
      for (int i=-1;i<=1;++i) {
        const int dx=x+i*size/5;
        drawLineAlpha(dx,y+size/6,dx-size/12,y+size/3,blue,255);
        drawLineAlpha(dx+1,y+size/6,dx-size/12+1,y+size/3,blue,255);
        if (icon==WeatherIcon::FreezingRain) drawCircle(dx-size/12,y+size/3+2,2,cloud);
      }
    } else if (icon==WeatherIcon::Snow) {
      for (int i=-1;i<=1;++i) {
        const int sx=x+i*size/5, sy=y+size/4;
        drawLineAlpha(sx-3,sy,sx+3,sy,cloud,255);
        drawLineAlpha(sx,sy-3,sx,sy+3,cloud,255);
        drawLineAlpha(sx-2,sy-2,sx+2,sy+2,cloud,255);
      }
    } else if (icon==WeatherIcon::Thunderstorm) {
      drawFilledTriangleAlpha(x+4,y+size/8,x-size/6,y+size/3,x+1,y+size/3,sun,255);
      drawFilledTriangleAlpha(x-1,y+size/4,x+size/7,y+size/4,x-size/12,y+size/2,sun,255);
    } else if (icon==WeatherIcon::Fog) {
      drawLineAlpha(x-size/3,y+size/4,x+size/3,y+size/4,shadow,255);
      drawLineAlpha(x-size/4,y+size/3+2,x+size/4,y+size/3+2,cloud,255);
    } else if (icon==WeatherIcon::Unknown) {
      drawTextSoft(x-5,y+size/4,"?",shadow,1);
    }
  }
}
void weatherCenteredAt(int x,int y,const char* value,uint16_t color,int scale=1) {
  drawTextSoft(x-textWidth(value,scale)/2,y,value,color,scale);
}
uint16_t weatherCategoryColor(const char* category) {
  if (!strcmp(category,"LIFR")) return rgb565(238,115,244);
  if (!strcmp(category,"IFR")) return rgb565(255,111,113);
  if (!strcmp(category,"MVFR")) return rgb565(112,183,255);
  if (!strcmp(category,"VFR")) return rgb565(105,232,164);
  return rgb565(153,176,194);
}
uint16_t weatherInkColor(micro_radar::weather::ReportInk ink) {
  using micro_radar::weather::ReportInk;
  switch (ink) {
    case ReportInk::Time: return rgb565(136,185,255);
    case ReportInk::Wind: return rgb565(92,225,245);
    case ReportInk::Visibility: return rgb565(121,234,165);
    case ReportInk::Ceiling: return rgb565(255,211,112);
    case ReportInk::Weather: return rgb565(255,153,116);
    case ReportInk::Pressure: return rgb565(191,158,255);
    case ReportInk::Temperature: return rgb565(169,189,204);
    case ReportInk::Change: return rgb565(240,155,247);
    case ReportInk::Remark: return rgb565(137,160,177);
    default: return rgb565(234,244,250);
  }
}
void weatherValue(int cx,int y,const char* value,uint16_t color,int width,int scale=3) {
  while (scale>1 && textWidth(value,scale)>width) --scale;
  weatherCenteredAt(cx,y,value,color,scale);
}
void weatherGraphicTime(uint32_t epoch,char* out,size_t size,bool day=false) {
  if (displayState().weatherLocalTime) micro_radar::weather::localWeatherTime(epoch,out,size,day);
  else micro_radar::weather::utcTime(epoch,out,size,day);
}
void drawWeatherReport(const micro_radar::WeatherSnapshot& data,uint16_t text,uint16_t muted,uint16_t accent) {
  using namespace micro_radar;
  const bool metar=displayState().weatherView==1;
  const char* raw=metar ? data.rawMetar : data.rawTaf;
  const bool available=metar ? data.hasMetar : data.hasTaf;
  const uint16_t maximum=weather::reportMaxScroll(raw);
  const uint16_t scroll=min<uint16_t>(displayState().weatherScrollOffset,maximum);
  char label[64] {};
  snprintf(label,sizeof(label),"%s %s",metar ? "METAR" : "TAF",metar ? data.metarStation : data.tafStation);
  drawCenteredText(64,label,accent,2);
  if (available) {
    char timeText[24] {};
    weather::utcTime(metar ? data.observedAt : data.tafFrom,timeText,sizeof(timeText),true);
    snprintf(label,sizeof(label),"%s %s / UTC",metar ? "OBSERVED" : "VALID FROM",timeText);
    drawCenteredText(94,label,muted,1);
    using weather::ReportInk;
    drawTextSoft(86,109,"WIND",weatherInkColor(ReportInk::Wind));
    drawTextSoft(148,109,"VIS",weatherInkColor(ReportInk::Visibility));
    drawTextSoft(202,109,"CIG",weatherInkColor(ReportInk::Ceiling));
    drawTextSoft(253,109,"WX",weatherInkColor(ReportInk::Weather));
    drawTextSoft(297,109,"TIME",weatherInkColor(ReportInk::Time));
    drawTextSoft(351,109,"QNH",weatherInkColor(ReportInk::Pressure));
    char lines[12][27] {};
    ReportInk inks[12][26] {};
    weather::reportLines(raw,scroll/weather::kReportLineHeight,lines,12,inks);
    for (unsigned i=0;i<12;++i) {
      int x=84;
      const int y=weather::kReportTop+static_cast<int>(i)*weather::kReportLineHeight-scroll%weather::kReportLineHeight;
      for (unsigned c=0;lines[i][c] && c<26;++c) {
        const auto glyph=micro_radar::text::Glyph{static_cast<uint32_t>(lines[i][c]),micro_radar::text::None};
        drawChar(x+1,y+1,glyph,rgb565(0,0,0),2,76,404,weather::kReportTop,weather::kReportBottom);
        drawChar(x,y,glyph,weatherInkColor(inks[i][c]),2,76,404,weather::kReportTop,weather::kReportBottom);
        x+=textAdvance(lines[i][c])*2;
      }
    }
    if (maximum) {
      const int height=weather::kReportBottom-weather::kReportTop;
      const int thumb=max(18,height*height/(height+maximum));
      fillRoundRectAlpha(406,weather::kReportTop,3,height,1,rgb565(16,39,55),255);
      fillRoundRectAlpha(406,weather::kReportTop+(height-thumb)*scroll/maximum,3,thumb,1,accent,255);
    }
    snprintf(label,sizeof(label),"%s",(metar ? data.metarTruncated : data.tafTruncated) ? "REPORT TRUNCATED" : maximum ? "SWIPE UP / DOWN" : "");
    drawCenteredText(394,label,muted,1);
  } else {
    drawWeatherIcon(240,205,80,WeatherIcon::Unknown);
    drawCenteredText(272,metar ? "NO METAR AVAILABLE" : "NO TAF AVAILABLE",text,2);
    drawCenteredText(304,data.loading ? "LOADING..." : data.status,muted,1);
  }
  fillRoundRectAlpha(196,410,88,34,10,rgb565(16,56,65),255);
  weatherCenteredAt(240,421,"BACK",text);
}
void drawWeatherPage() {
  using namespace micro_radar;
  const auto& data=displayState().weather;
  const uint16_t bg=rgb565(5,15,25), text=rgb565(234,244,250);
  const uint16_t muted=rgb565(143,171,189), accent=rgb565(87,219,205), amber=rgb565(255,197,92);
  for (int y=0;y<kHeight;++y) for (int x=0;x<kWidth;++x) putPixel(x,y,bg);
  drawCircleAlpha(240,240,234,accent,85);
  drawCenteredText(22,"NOAA AVIATION WEATHER",muted,1);
  if (displayState().weatherView) {
    drawWeatherReport(data,text,muted,accent);
  } else {
    drawCenteredText(43,displayState().weatherLocalTime ? "LOCAL WEATHER" : "WEATHER / UTC",text,2);
    char label[96] {}, stamp[24] {};
    const uint32_t now=weather::currentEpoch(data,millis());
    const bool old=data.hasMetar && now && now>data.observedAt+90*60;
    const bool expired=data.hasTaf && now && now>=data.tafTo;
    if (data.hasMetar) {
      snprintf(label,sizeof(label),"NOW / METAR %s / %.1f NM",data.metarStation,data.metarDistanceNm);
      drawCenteredText(70,label,accent,1);
      weatherGraphicTime(data.observedAt,stamp,sizeof(stamp));
      if (!displayState().wifiConnected) snprintf(label,sizeof(label),"OFFLINE - SAVED REPORT / %s",stamp);
      else if (old) snprintf(label,sizeof(label),"OLD METAR / OBSERVED %s",stamp);
      else if (data.updateFailed) snprintf(label,sizeof(label),"UPDATE FAILED / OBSERVED %s",stamp);
      else if (now) snprintf(label,sizeof(label),"OBS %s / %lu MIN AGO%s",stamp,
               static_cast<unsigned long>(now>=data.observedAt ? (now-data.observedAt)/60 : 0),data.loading ? " / UPDATING" : "");
      else snprintf(label,sizeof(label),"OBS %s / AGE UNKNOWN",stamp);
      drawCenteredText(88,label,old || data.updateFailed || !displayState().wifiConnected ? amber : muted,1);
      fillRoundRectAlpha(68,102,246,66,10,rgb565(12,35,49),255);
      fillRoundRectAlpha(324,102,90,66,10,rgb565(14,37,47),255);
      weatherCenteredAt(191,110,"WIND / GUSTS (KT)",muted);
      weatherValue(191,133,weather::compactMetric(data.current.wind),rgb565(92,225,245),230,3);
      weatherCenteredAt(369,110,"CATEGORY",muted);
      weatherValue(369,133,data.current.category[0] ? data.current.category : "--",weatherCategoryColor(data.current.category),82,3);
      char visibility[16] {}, ceiling[18] {};
      weather::metricNumber(data.current.visibility,visibility,sizeof(visibility));
      weather::metricNumber(data.current.ceiling,ceiling,sizeof(ceiling),true);
      weatherCenteredAt(148,185,"VISIBILITY (SM)",muted);
      weatherCenteredAt(329,185,"CEILING (FT AGL)",muted);
      weatherValue(148,207,visibility,text,150,3);
      weatherValue(329,207,ceiling,weatherCategoryColor(data.current.category),164,3);
      drawWeatherIcon(112,253,30,data.current.icon);
      snprintf(label,sizeof(label),"%s / %s",data.current.description,data.temperature);
      weatherCenteredAt(267,249,label,muted);

    } else {
      drawWeatherIcon(240,146,70,WeatherIcon::Unknown);
      const bool waiting=data.loading || !data.status[0] || !strcmp(data.status,"Finding nearby weather stations");
      drawCenteredText(202,!displayState().wifiConnected ? "WI-FI DISCONNECTED" : waiting ? "LOADING WEATHER" : "NO METAR AVAILABLE",text,2);
      drawCenteredText(237,!displayState().wifiConnected ? "CONNECT WI-FI TO LOAD REPORTS" : data.loading ? "LOADING NEARBY REPORTS..." : data.status,muted,1);
      drawCenteredText(264,"RADAR LOCATION / NEAREST STATION",muted,1);
    }
    drawLineAlpha(96,274,384,274,accent,70);
    if (data.hasTaf && !expired) {
      const uint8_t pages=weather::forecastPages(data,now), page=min<uint8_t>(displayState().weatherPage,pages-1);
      snprintf(label,sizeof(label),"TAF %s / %.1f NM / %u/%u%s",data.tafStation,data.tafDistanceNm,page+1,pages,pages>1 ? " / SWIPE UP" : "");
      drawCenteredText(286,label,accent,1);
      unsigned shown=0, skipped=0;
      for (unsigned i=0;i<data.forecastCount && shown<weather::kForecastCardsPerPage;++i) {
        const auto& period=data.forecasts[i];
        if (now && period.to<=now) continue;
        if (skipped++ < page*weather::kForecastCardsPerPage) continue;
        const int cx=146+shown*188;
        fillRoundRectAlpha(cx-85,302,170,102,10,rgb565(14,32,48),255);
        weatherGraphicTime(period.from,stamp,sizeof(stamp),true);
        weatherCenteredAt(cx,309,stamp,muted);
        snprintf(label,sizeof(label),"%s / %s",!strcmp(period.change,"BASE") ? "FROM" : period.change,
                 period.conditions.category[0] ? period.conditions.category : "--");
        weatherCenteredAt(cx-10,326,label,weatherCategoryColor(period.conditions.category));
        drawWeatherIcon(cx+66,331,26,period.conditions.icon);
        weatherValue(cx,342,weather::compactMetric(period.conditions.wind),rgb565(92,225,245),158,2);
        char visibility[16] {}, ceiling[18] {};
        weather::metricNumber(period.conditions.visibility,visibility,sizeof(visibility));
        weather::metricNumber(period.conditions.ceiling,ceiling,sizeof(ceiling),true);
        weatherCenteredAt(cx-43,362,"VIS SM",muted);
        weatherCenteredAt(cx+41,362,"CIG FT",muted);
        weatherValue(cx-43,375,visibility,text,76,2);
        weatherValue(cx+41,375,ceiling,weatherCategoryColor(period.conditions.category),76,2);
        weatherCenteredAt(cx,394,period.conditions.icon==WeatherIcon::Unknown ? "Not specified" : period.conditions.description,muted);
        ++shown;
      }
      if (!shown) drawCenteredText(355,"SEE TAF FOR FULL FORECAST",muted,1);
    } else {
      drawCenteredText(300,expired ? "TAF EXPIRED" : "TAF FORECAST",accent,1);
      drawCenteredText(354,data.loading ? "LOADING FORECAST..." : "NO CURRENT TAF WITHIN 150 NM",muted,1);
    }
    fillRoundRectAlpha(112,410,120,34,10,rgb565(16,39,55),255);
    fillRoundRectAlpha(248,410,120,34,10,rgb565(16,39,55),255);
    weatherCenteredAt(172,420,"METAR",text,2);
    weatherCenteredAt(308,420,"TAF",text,2);
  }
  drawCenteredText(457,"RADAR <   > BRIEFING",muted,1);
}
