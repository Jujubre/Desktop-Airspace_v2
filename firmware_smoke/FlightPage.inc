#include "../firmware/include/flight/WorldCoast.inc"
#include "FlightGlobe.inc"

bool flight_cache_valid=false;
uint32_t flight_cache_hash=0;

void drawFlightWorld(const micro_radar::flight::Snapshot& data,uint16_t ink,uint16_t muted,uint16_t accent,bool estimated=false) {
  using namespace micro_radar::flight;
  const GlobeView view=flight_globe_valid ? flight_globe_view : GlobeView(data.hasPosition ? data.position.latitude : 20,data.hasPosition ? data.position.longitude : -30,flightZoomFactor());
  if (flight_globe_valid && scene_framebuffer) memcpy(framebuffer,scene_framebuffer,480*480*sizeof(uint16_t));
  else drawFilledCircle(240,240,GlobeView::radius,rgb565(8,39,60));
  drawCircleAlpha(240,240,GlobeView::radius+3,rgb565(74,183,219),70);
  drawCircleAlpha(240,240,GlobeView::radius+1,rgb565(83,198,230),150);
  const uint16_t grid=rgb565(70,123,144), coast=rgb565(130,183,155);
  for (int lat=-60;lat<=60;lat+=30) for (int lon=-180;lon<180;lon+=3)
    drawGlobeSegment(view,sphereVector(lat,lon),sphereVector(lat,lon+3),grid,flight_atlas.ready()?22:45);
  for (int lon=-180;lon<180;lon+=30) for (int lat=-90;lat<90;lat+=3)
    drawGlobeSegment(view,sphereVector(lat,lon),sphereVector(lat+3,lon),grid,flight_atlas.ready()?22:45);
  SphereVector previous {};
  bool connected=false;
  if(!flight_atlas.ready()) for (const auto& vertex:kFlightCoast) {
    if (vertex[0]==32767) { connected=false; continue; }
    const auto point=sphereVector(vertex[1]/10.0f,vertex[0]/10.0f);
    if (connected) drawGlobeSegment(view,previous,point,coast,110);
    previous=point; connected=true;
  }
  // Shade the poles of the display for the shared header/footer overlays.
  drawFlightGlobeHudShade();
  if (data.hasPosition) {
    bool used[kFlightPlaceCount] {};
    int occupiedX[5] {},occupiedY[5] {},occupiedWidth[5] {},placed=0;
    for (int slot=0;slot<5;++slot) {
      int selected=-1; double best=50000;
      for (unsigned i=0;i<kFlightPlaceCount;++i) {
        const auto& city=kFlightPlaces[i]; const auto point=view.project(city.latitude,city.longitude);
        if (used[i] || point.depth<=0 || point.x<65 || point.x>415 || point.y<155 || point.y>329) continue;
        const double d=cityDistanceKm(data.position.latitude,data.position.longitude,city.latitude,city.longitude);
        if (d<best) { best=d; selected=i; }
      }
      if(selected<0)break;
      used[selected]=true; const auto& city=kFlightPlaces[selected]; const auto point=view.project(city.latitude,city.longitude);
      const int width=textWidth(city.name),x=max(50,min(430-width,static_cast<int>(point.x)+6)),y=point.y-4;
      bool overlap=false;
      for(int i=0;i<placed;++i) if(abs(y-occupiedY[i])<16 && x<occupiedX[i]+occupiedWidth[i]+7 && x+width+7>occupiedX[i])overlap=true;
      if(overlap)continue;
      drawFilledCircle(point.x,point.y,2,ink);fillRoundRectAlpha(x-3,y-3,width+6,14,3,rgb565(4,15,23),215);
      drawTextSoft(x,y,city.name,ink);occupiedX[placed]=x;occupiedY[placed]=y;occupiedWidth[placed++]=width;
    }
  }
  if (data.hasRoute) {
    const auto from=view.project(data.originLat,data.originLon),to=view.project(data.destinationLat,data.destinationLon);
    const GlobePoint points[]={from,to};
    const char* labels[]={data.origin,data.destination};
    for (unsigned i=0;i<2;++i) if (points[i].depth>0) {
      const int x=lroundf(points[i].x),y=lroundf(points[i].y);
      if (y<145 || y>347) continue;
      drawFilledCircle(x,y,3,ink);
      const int tx=max(54,min(404,x+8)),ty=y<330 ? y+6 : y-16;
      fillRoundRectAlpha(tx-3,ty-3,textWidth(labels[i])+6,16,4,rgb565(3,18,27),210);
      drawTextSoft(tx,ty,labels[i],ink);
    }
  }
  for (unsigned i=1;i<data.trailCount;++i) drawGlobeTrail(view,data.trail[i-1],data.trail[i],accent);
  if (estimated && data.trailCount) {
    const auto& last=data.trail[data.trailCount-1];
    const auto from=sphereVector(last.latitude,last.longitude),to=sphereVector(data.position.latitude,data.position.longitude);
    for (unsigned i=0;i<12;i+=2) {
      SphereVector a,b;
      if (sphereInterpolate(from,to,i/12.0f,a) && sphereInterpolate(from,to,(i+1)/12.0f,b))
        drawGlobeSegment(view,a,b,rgb565(255,196,112),220,2);
    }
  }
  if (data.hasPosition) {
    const auto point=view.project(data.position.latitude,data.position.longitude);
    if (point.depth>=0) {
      const int x=lroundf(point.x),y=lroundf(point.y);
      drawFilledCircleAlpha(x,y,18,rgb565(3,18,27),140);
      const uint32_t age=positionAge(data,millis());
      const int uncertainty=estimated ? min(64,15+static_cast<int>(age/120)) : 13;
      const uint16_t marker=estimated ? rgb565(255,196,112) : accent;
      drawDashedCircleAlpha(x,y,uncertainty,marker,110,1);
      drawCircleAlpha(x,y,13,marker,170);
      if (data.position.hasTrack) {
        // Share the radar's sprite, degree-based rotations, tint and icon size.
        MicroRadarDisplayAircraft aircraft {};
        aircraft.x=x-240; aircraft.y=y-240;
        aircraft.headingDeg=static_cast<int16_t>(lround(data.position.trackDeg));
        aircraft.iconType=AIRCRAFT_ICON_NARROW_JET;
        drawAircraftMarker(aircraft,marker);
      } else drawFilledCircle(x,y,5,marker);
    }
  } else drawCenteredText(250,data.arrivedAt?"FLIGHT COMPLETED":"AWAITING A POSITION",muted,1);
  drawFilledCircleAlpha(130,352,19,rgb565(6,19,28),230);
  drawFilledCircleAlpha(350,352,19,rgb565(6,19,28),230);
  drawCircleAlpha(130,352,19,accent,180);drawCircleAlpha(350,352,19,accent,180);
  drawTextSoft(125,345,"-",ink,2); drawTextSoft(345,345,"+",ink,2);
  char zoom[32] {}; snprintf(zoom,sizeof(zoom),"GLOBE %.1fX / NORTH UP",flightZoomFactor());
  drawCenteredText(349,zoom,muted);
}

void drawFlightTape(int x,bool altitude,const micro_radar::flight::Snapshot& data,uint16_t ink,uint16_t accent) {
  using namespace micro_radar::flight;
  const uint16_t dark=rgb565(5,12,20),amber=rgb565(255,196,112);
  const bool available=altitude ? (data.position.hasAltitude || data.hasLastAltitude) : data.position.hasSpeed;
  const uint32_t age=altitude ? (data.position.hasAltitude ? positionAge(data,millis()) : lastAltitudeAge(data,millis())) : positionAge(data,millis());
  const bool old=age>120;
  const double value=altitude ? (data.position.hasAltitude ? data.position.altitudeFt : data.lastAltitudeFt) : data.position.speedKt;
  fillRoundRectAlpha(x,161,76,176,6,dark,230);
  drawLineAlpha(altitude?x:x+75,161,altitude?x:x+75,337,ink,150);
  const char* heading=altitude ? "ALT FT" : "GS KT";
  drawTextSoft(x+(76-textWidth(heading))/2,145,heading,ink);
  char label[28] {};
  if (available) {
    const int step=altitude?500:20;
    const int base=static_cast<int>(floor(value/step))*step;
    for (int tick=-5;tick<=5;++tick) {
      const int number=base+tick*step;
      const int y=248-static_cast<int>((number-value)*(altitude?.048:1.1));
      if (number<0 || y<167 || y>311) continue;
      snprintf(label,sizeof(label),"%d",number);
      drawTextSoft(altitude?x+15:x+59-textWidth(label),y-3,label,ink);
      drawLineAlpha(altitude?x+1:x+64,y,altitude?x+9:x+74,y,ink,230);
    }
  }
  const uint16_t color=old?amber:accent;
  fillRect(x-2,233,80,32,dark);
  drawLine(x-2,233,x+78,233,color); drawLine(x-2,265,x+78,265,color);
  if (altitude) drawFilledTriangle(x,242,x-9,249,x,256,color);
  else drawFilledTriangle(x+76,242,x+85,249,x+76,256,color);
  if (available) snprintf(label,sizeof(label),"%s%d",!altitude && data.position.motionDerived?"~":"",static_cast<int>(lround(value)));
  else snprintf(label,sizeof(label),"---");
  const int scale=2;
  drawTextSoft(x+(76-textWidth(label,scale))/2,242,label,available?color:ink,scale);
  if (altitude && available && old) snprintf(label,sizeof(label),"LAST %luM",static_cast<unsigned long>(age/60));
  else snprintf(label,sizeof(label),"%s",altitude?(available?"RECEIVED":"NO DATA"):(data.position.motionDerived?"DERIVED":"GROUND"));
  drawTextSoft(x+(76-textWidth(label))/2,322,label,available?color:ink);
}

void drawFlightCockpit(const micro_radar::flight::Snapshot& data,uint16_t ink,uint16_t muted,uint16_t accent) {
  using namespace micro_radar::flight;
  const uint16_t sky=rgb565(23,88,138),earth=rgb565(112,65,31),yellow=rgb565(255,220,60);
  fillRoundRectAlpha(127,143,226,192,10,sky,255);
  fillRect(127,252,226,83,earth);
  drawWideLineAlpha(127,252,353,252,ink,240,2);
  // Decorative level attitude, independent of the received ground track.
  for (int pitch=-20;pitch<=20;pitch+=5) {
    if (!pitch) continue;
    const int y=252-pitch*3;
    const int half=pitch%10?15:27;
    drawLineAlpha(240-half,y,240+half,y,ink,190);
    if (pitch%10==0) {
      char label[8] {}; snprintf(label,sizeof(label),"%d",abs(pitch));
      drawTextSoft(240+half+7,y-3,label,ink);
    }
  }
  for (int angle=-60;angle<=60;angle+=10) {
    const float r=0.0174532925f,a=angle*r;
    const int length=angle%30?5:11;
    drawLineAlpha(240+sin(a)*91,252-cos(a)*91,240+sin(a)*(91+length),252-cos(a)*(91+length),ink,230);
  }
  drawFilledTriangle(240,154,234,164,246,164,yellow);
  drawWideLineAlpha(193,252,225,252,yellow,255,3);
  drawWideLineAlpha(255,252,287,252,yellow,255,3);
  drawLine(225,252,225,260,yellow); drawLine(255,252,255,260,yellow);
  drawFilledCircle(240,252,3,yellow);
  // Staggered geographic tags in the forward view; nearest-city context is
  // also shown below the instrument even when nothing lies directly ahead.
  if (data.hasPosition && data.position.hasTrack) {
    bool used[kFlightPlaceCount] {};
    for (int slot=0;slot<3;++slot) {
      const int selected=forwardFlightPlace(data.position.latitude,data.position.longitude,data.position.trackDeg,used);
      if (selected<0) break;
      used[selected]=true; const auto& city=kFlightPlaces[selected];
      const double bearing=cityBearing(data.position.latitude,data.position.longitude,city.latitude,city.longitude);
      const double distance=cityDistanceKm(data.position.latitude,data.position.longitude,city.latitude,city.longitude);
      const double relative=angleDifference(bearing,data.position.trackDeg);
      char label[48] {}; snprintf(label,sizeof(label),"%s %d KM",city.name,static_cast<int>(lround(distance)));
      const int width=textWidth(label),targetX=240+relative*1.95;
      const int x=max(133,min(347-width,targetX-width/2)),y=184+slot*21;
      fillRoundRectAlpha(x-3,y-3,width+6,15,3,rgb565(3,18,28),220);
      drawTextSoft(x,y,label,ink);
      drawLineAlpha(targetX,y+12,targetX,246,ink,90);
      drawFilledTriangle(targetX,248,targetX-3,243,targetX+3,243,accent);
    }
  }
  // Horizontal track ribbon. This is TRK, not magnetic heading.
  fillRect(128,339,224,29,rgb565(4,11,20));
  if (data.position.hasTrack) {
    const int base=static_cast<int>(data.position.trackDeg/10)*10;
    for (int offset=-60;offset<=60;offset+=10) {
      const int track=base+offset,x=240+angleDifference(track,data.position.trackDeg)*2.2;
      if (x<135 || x>345) continue;
      drawLine(x,340,x,345,ink);
      if (track%30==0) { char label[8] {}; snprintf(label,sizeof(label),"%02d",((track+360)%360)/10); drawTextSoft(x-textWidth(label)/2,348,label,ink); }
    }
    char label[24] {}; snprintf(label,sizeof(label),"TRK %03d",static_cast<int>(lround(data.position.trackDeg))%360);
    fillRoundRectAlpha(210,351,60,16,3,rgb565(3,10,19),255); drawTextSoft(240-textWidth(label)/2,354,label,rgb565(255,123,235));
  } else drawCenteredText(350,"TRACK UNAVAILABLE",muted);
  drawFlightTape(48,false,data,ink,accent);
  drawFlightTape(356,true,data,ink,accent);
}

#include "FlightIdle.inc"

void drawFlightPage() {
  using namespace micro_radar::flight;
  const auto& observed=displayState().followedFlight;
  if(idleDisplay(observed)){drawFlightIdle(observed);return;}
  const auto displayed=displayPosition(observed,millis());
  auto data=observed;
  data.position=displayed.position;
  const uint16_t ink=rgb565(232,242,247), muted=rgb565(138,165,183), accent=rgb565(86,224,192);
  for (int y=0;y<kHeight;++y) for (int x=0;x<kWidth;++x)
    framebuffer[y*kWidth+x]=((x-240)*(x-240)+(y-240)*(y-240)<=238*238) ? rgb565(6,15,25) : 0;
  if (!displayState().flightView) drawFlightWorld(data,ink,muted,accent,displayed.estimated);
  drawCenteredText(39,"WHERE IN THE AIR IS",muted,1);
  char title[56] {};
  snprintf(title,sizeof(title),"%s?",data.target.name[0] ? data.target.name : "Phil");
  int scale=3;
  while (scale>1 && textWidth(title,scale)>300) --scale;
  drawCenteredText(58,title,ink,scale);
  char label[100] {};
  if(data.target.number[0])snprintf(label,sizeof(label),"%s  /  %s",data.target.number,data.target.date);
  else snprintf(label,sizeof(label),"SET YOUR FLIGHT FROM YOUR PHONE");
  drawCenteredText(94,label,accent,1);
  const bool fresh=!displayed.estimated && (data.phase==Phase::Live || data.phase==Phase::Ground);
  const char* status=displayed.estimated ? estimateLabel(displayed.approximation) :
    !displayState().wifiConnected && data.target.enabled ? "OFFLINE / LAST RECEIVED DATA" : phaseLabel(data.phase);
  drawCenteredText(120,status,fresh && displayState().wifiConnected ? accent : rgb565(255,196,112),1);
  if (displayState().flightView) drawFlightCockpit(data,ink,muted,accent);

  char context[90]="NO GEOGRAPHIC POSITION",age[64]="POSITION AGE UNKNOWN";
  if (data.hasPosition) {
    double distance=0;const int nearest=nearestFlightPlace(data.position.latitude,data.position.longitude,&distance);
    if (nearest>=0) snprintf(context,sizeof(context),"%sNEAR %s / %d KM",displayed.estimated?"~ ":"",kFlightPlaces[nearest].name,static_cast<int>(lround(distance)));
  }
  drawCenteredText(378,context,ink);
  const uint32_t seconds=positionAge(observed,millis());
  if (seconds!=UINT32_MAX) {
    if (seconds<60) snprintf(age,sizeof(age),"SIGNAL %lu S AGO",static_cast<unsigned long>(seconds));
    else snprintf(age,sizeof(age),"SIGNAL %lu MIN AGO%s",static_cast<unsigned long>(seconds/60),displayed.approximation>=2?" / UNCERTAINTY GROWING":"");
  }
  drawCenteredText(398,age,displayed.approximation>=2 ? rgb565(255,171,94) : muted);
  drawCenteredText(410,displayState().flightView ? "SYNTHETIC HORIZON / GROUND SPEED" : displayed.estimated ? "DOTTED = ESTIMATE / RING = AGE GUIDE" : "PINCH OR +/- TO ZOOM / TAP FOR COCKPIT",muted);
  drawCenteredText(424,"BACK TO RADAR",accent,1);
  drawCenteredText(446,data.source==Source::Airframes ? "AIRFRAMES.IO / COMMUNITY FEEDERS" :
    data.source==Source::AvioAdsc ? "AVIOADSB / CC BY-NC 4.0" : "ADSB.FI / TAP TO CHANGE VIEW",muted,1);
  // Zoomed geography and tape edges must stay within the physical round LCD.
  for (int y=0;y<480;++y) for(int x=0;x<480;++x)
    if((x-240)*(x-240)+(y-240)*(y-240)>238*238)framebuffer[y*480+x]=0;

}
