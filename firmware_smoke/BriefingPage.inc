bool briefing_cache_valid=false;
uint32_t briefing_cache_hash=0;

void drawBriefingIcon(int x,int y,micro_radar::BriefingHazard hazard,uint16_t color) {
  using micro_radar::BriefingHazard;
  if(hazard==BriefingHazard::Thunderstorm)drawWeatherIcon(x,y,42,micro_radar::WeatherIcon::Thunderstorm);
  else if(hazard==BriefingHazard::Icing) {
    for(int a=0;a<180;a+=60) {
      const float angle=a*.01745329252f;
      drawLineAlpha(x-cosf(angle)*14,y-sinf(angle)*14,x+cosf(angle)*14,y+sinf(angle)*14,color,255);
    }
    drawCircleAlpha(x,y,19,color,90);
  } else if(hazard==BriefingHazard::Turbulence||hazard==BriefingHazard::MountainWave) {
    for(int row=-1;row<=1;++row) {
      drawLineAlpha(x-18,y+row*10,x-6,y+row*10-5,color,255);
      drawLineAlpha(x-6,y+row*10-5,x+5,y+row*10+4,color,255);
      drawLineAlpha(x+5,y+row*10+4,x+18,y+row*10-2,color,255);
    }
  } else {
    drawCircleAlpha(x,y,18,color,180);weatherCenteredAt(x,y-5,"!",color,2);
  }
}
void drawBriefingPage() {
  using namespace micro_radar;
  const uint16_t bg=rgb565(5,15,25),text=rgb565(234,244,250),muted=rgb565(143,171,189);
  const uint16_t accent=rgb565(87,219,205),amber=rgb565(255,197,92),red=rgb565(255,119,119);
  for(int y=0;y<kHeight;++y)for(int x=0;x<kWidth;++x)putPixel(x,y,bg);
  drawCircleAlpha(240,240,234,accent,85);
  drawCenteredText(26,"AVIATIONWEATHER.GOV / NOAA",muted,1);
  drawCenteredText(48,"LOCAL BRIEFING",text,2);
  drawCenteredText(78,"RADAR LOCATION / WITHIN 150 NM",muted,1);
  const auto* data=displayState().briefing;
  if(!data) {
    drawCenteredText(204,"BRIEFING UNAVAILABLE",text,2);
    drawCenteredText(240,"RESTART TO RETRY",muted,1);
    drawCenteredText(457,"WEATHER <   > RADAR",muted,1);return;
  }
  const uint32_t now=briefing::currentEpoch(*data,millis());
  const bool sigmet=displayState().briefingType!=0;
  const auto& product=sigmet?data->sigmets:data->pireps;
  uint8_t indexes[kBriefingReportLimit] {};
  const unsigned count=briefing::visible(product,sigmet,now,indexes);
  char label[96] {},stamp[32] {};
  if(displayState().briefingRaw&&displayState().briefingSelected<product.count) {
    const auto& report=product.reports[displayState().briefingSelected];
    snprintf(label,sizeof(label),"%s / %s",sigmet?"SIGMET":"PIREP",report.id);
    weatherValue(240,102,label,accent,328,2);
    weatherGraphicTime(sigmet?report.from:report.observedAt,stamp,sizeof(stamp),true);
    snprintf(label,sizeof(label),"%s / %s",stamp,report.altitude);drawCenteredText(127,label,muted,1);
    const uint8_t pages=weather::reportPages(report.raw);
    const uint8_t page=min<uint8_t>(displayState().briefingPage,pages-1);
    char lines[10][27] {};weather::reportLines(report.raw,page*10,lines,10);
    for(unsigned i=0;i<10;++i)drawTextSoft(84,151+i*23,lines[i],text,2);
    snprintf(label,sizeof(label),"PAGE %u/%u%s%s",page+1,pages,report.truncated?" / TEXT TRUNCATED":"",briefing::current(report,sigmet,now)?"":" / EXPIRED");
    drawCenteredText(392,label,report.truncated?amber:muted,1);
    fillRoundRectAlpha(196,410,88,34,10,rgb565(16,56,65),255);weatherCenteredAt(240,421,"BACK",text);
  } else {
    for(unsigned tab=0;tab<2;++tab) {
      const int x=tab?248:104;
      fillRoundRectAlpha(x,100,128,34,10,tab==displayState().briefingType?rgb565(18,72,73):rgb565(16,39,55),255);
      const auto& p=tab?data->sigmets:data->pireps;
      const unsigned visible=briefing::visible(p,tab!=0,now);
      if(p.fetched)snprintf(label,sizeof(label),"%s %u",tab?"SIGMET":"PIREP",visible);
      else snprintf(label,sizeof(label),"%s --",tab?"SIGMET":"PIREP");
      weatherCenteredAt(x+64,111,label,tab==displayState().briefingType?text:muted);
    }
    const bool old=now&&product.checkedAt&&now>=product.checkedAt+15*60;
    if(!displayState().wifiConnected)snprintf(label,sizeof(label),"OFFLINE / SAVED REPORTS");
    else if(product.loading)snprintf(label,sizeof(label),"UPDATING %s...",sigmet?"SIGMET":"PIREP");
    else if(product.failed)snprintf(label,sizeof(label),"UPDATE FAILED%s",product.fetched?" / SAVED REPORTS":"");
    else if(!product.fetched)snprintf(label,sizeof(label),"LOADING %s...",sigmet?"SIGMET":"PIREP");
    else {
      weatherGraphicTime(product.checkedAt,stamp,sizeof(stamp));
      snprintf(label,sizeof(label),"%s %s%s%s",old?"OLD CHECK":"CHECKED",stamp,!sigmet?" / LAST 6H":"",product.skipped||product.limited?" / PARTIAL":"");
    }
    drawCenteredText(144,label,old||product.failed||!displayState().wifiConnected?amber:muted,1);
    const unsigned page=std::min<unsigned>(displayState().briefingPage,briefing::pages(count)-1);
    if(!count) {
      drawBriefingIcon(240,218,sigmet?BriefingHazard::Thunderstorm:BriefingHazard::Turbulence,muted);
      const char* empty=!product.fetched?(product.failed?"REPORTS UNAVAILABLE":"WAITING FOR REPORTS"):
        sigmet?"NO MATCHING SIGMET":"NO RECENT PIREP";
      drawCenteredText(271,empty,text,2);
      drawCenteredText(305,product.fetched?"WITHIN 150 NM OF RADAR":"CHECKING RADAR LOCATION",muted,1);
      drawCenteredText(329,product.skipped?"SOME REPORTS COULD NOT BE DECODED":!sigmet?"REPORT COVERAGE VARIES BY AREA":"AREA INTERSECTIONS / VALIDITY FILTERED",muted,1);
    }
    for(unsigned card=0;card<2&&page*2+card<count;++card) {
      const auto& report=product.reports[indexes[page*2+card]];
      const int y=164+card*110;
      const uint16_t color=report.urgent||report.severity>=4?red:report.severity>=3?amber:rgb565(122,206,245);
      fillRoundRectAlpha(66,y,348,98,11,rgb565(13,34,49),255);
      drawBriefingIcon(95,y+38,report.hazard,color);
      weatherValue(262,y+9,report.title,color,286,2);
      snprintf(label,sizeof(label),"%s / %s%.0f NM%s%s",report.altitude,report.inside?"IN AREA / ":"",report.distanceNm,
               sigmet?"":" ",sigmet?"":briefing::compass(report.bearingDeg));
      weatherCenteredAt(262,y+35,label,text);
      if(sigmet) {
        char until[32] {};weatherGraphicTime(report.from,stamp,sizeof(stamp));weatherGraphicTime(report.to,until,sizeof(until));
        snprintf(label,sizeof(label),"%s - %s",stamp,until);
      } else {
        weatherGraphicTime(report.observedAt,stamp,sizeof(stamp));
        if(now)snprintf(label,sizeof(label),"%s / %lu MIN AGO%s",stamp,static_cast<unsigned long>(now>=report.observedAt?(now-report.observedAt)/60:0),report.urgent?" / URGENT":"");
        else snprintf(label,sizeof(label),"%s / AGE UNKNOWN",stamp);
      }
      weatherCenteredAt(262,y+56,label,muted);
      char detail[48] {};snprintf(detail,sizeof(detail),"%s",report.detail);
      if(strlen(report.detail)>=sizeof(detail))memcpy(detail+44,"...",4);
      weatherValue(262,y+76,detail,muted,286,1);
    }
    snprintf(label,sizeof(label),"%u/%u%s",page+1,briefing::pages(count),product.total>product.count?" / MORE REPORTS AT SOURCE":"");
    drawCenteredText(390,label,muted,1);
    weatherCenteredAt(240,421,"TAP A REPORT",muted);
  }
  fillRoundRectAlpha(104,410,80,34,10,rgb565(16,39,55),255);
  fillRoundRectAlpha(296,410,80,34,10,rgb565(16,39,55),255);
  weatherCenteredAt(144,421,"PREV",text);weatherCenteredAt(336,421,"NEXT",text);
  drawCenteredText(457,"WEATHER <   > RADAR",muted,1);
}
