#define MICRO_RADAR_NATIVE_RENDER
#include "../../../firmware_smoke/main.cpp"
#include <assert.h>
#include <string>
#include <vector>
#include <fstream>

uint32_t fakeNow=1000;
FakeSerial Serial;
std::vector<uint16_t> screen(480*480);
unsigned flushCount=0;
void esp_lcd_panel_draw_bitmap(esp_lcd_panel_handle_t,int x0,int y0,int x1,int y1,const void* pixels) {
  assert(x0>=0 && y0>=0 && x1<=480 && y1<=480);
  const auto* source=static_cast<const uint16_t*>(pixels);
  for (int y=y0;y<y1;++y) memcpy(screen.data()+y*480+x0,source+(y-y0)*(x1-x0),(x1-x0)*sizeof(uint16_t));
  ++flushCount;
}
void writePreview(const char* path) {
  FILE* file=fopen(path,"wb"); assert(file);
  fprintf(file,"P6\n480 480\n255\n");
  for (int y=0;y<480;++y) for (int x=0;x<480;++x) {
    const uint16_t value=screen[y*480+x];
    uint8_t rgb[]={static_cast<uint8_t>(((value>>11)&31)*255/31),
      static_cast<uint8_t>(((value>>5)&63)*255/63),static_cast<uint8_t>((value&31)*255/31)};
    if ((x-240)*(x-240)+(y-240)*(y-240)>240*240) memset(rgb,0,3);
    fwrite(rgb,1,3,file);
  }
  fclose(file);
}
void finishGlobe() {
  if(micro_radar::flight::idleDisplay(display_state.followedFlight)){assert(flight_idle_active);return;}
  for (unsigned i=0;i<70 && (!flight_globe_valid || flight_globe_building);++i) drawFrame();
  assert(flight_globe_valid && !flight_globe_building);
}
int main(int argc,char** argv) {
  assert(argc>=2);
  std::vector<uint8_t> atlasBytes;
  if(argc>3) {
    std::ifstream file(argv[3],std::ios::binary);
    atlasBytes.assign(std::istreambuf_iterator<char>(file),std::istreambuf_iterator<char>());
    assert(flight_atlas.open(atlasBytes.data(),atlasBytes.size()));
  }
  framebuffer=new uint16_t[480*480]{};
  static_framebuffer=new uint16_t[480*480]{};
  scene_framebuffer=new uint16_t[480*480]{};
  scene_build_framebuffer=new uint16_t[480*480]{};
  scene_build_state=new MicroRadarDisplayState{};
  dirty_framebuffer=new uint16_t[kDirtyBufferMaxPixels]{};
  flush_stripe=new uint16_t[480*12]{};
  static_cache_available=backlight_pwm_ready=true;
  display_state.brightness=220;
  display_state.wifiConnected=display_state.flightOpen=true;
  display_state.aircraftIconScale=display_state.aircraftTextScale=display_state.uiScale=100;
  auto& data=display_state.followedFlight;
  data.target.enabled=true;
  strcpy(data.target.name,"Phil"); strcpy(data.target.number,"AC870"); strcpy(data.target.date,"2026-12-17");
  strcpy(data.callsign,"ACA870");
  data.hasRoute=true; strcpy(data.origin,"YUL"); strcpy(data.destination,"CDG");
  data.originLat=45.47; data.originLon=-73.74; data.destinationLat=49.01; data.destinationLon=2.55;
  micro_radar::flight::Position position;
  position.latitude=49.5; position.longitude=-2.0;
  position.hasTrack=position.hasAltitude=position.hasSpeed=true;
  position.trackDeg=72; position.altitudeFt=35000; position.speedKt=450; position.ageSec=4;
  micro_radar::flight::acceptPosition(data,position,"c01234",fakeNow);
  data.phase=micro_radar::flight::Phase::Live;
  const std::string scenario=argv[1];
  const bool cockpit=scenario=="cockpit" || scenario=="cockpit_missing" || scenario=="cockpit_northamerica";
  if (cockpit) display_state.flightView=1;
  if (!cockpit) {
    data.position.latitude=53; data.position.longitude=-32;
    data.trailCount=0;
    for (int i=0;i<=24;++i) {
      auto& point=data.trail[data.trailCount++];
      point.latitude=45.47+7.53*sinf(i/24.0f*1.5707963f);
      point.longitude=-73.74+41.74*i/24.0f;
    }
  }
  if (scenario=="dateline") { data.position.latitude=20; data.position.longitude=179.9; }
  if (scenario=="polar") { data.position.latitude=90; data.position.longitude=0; }
  if (scenario=="cockpit_missing") {
    data.position.hasAltitude=data.position.hasSpeed=data.position.hasTrack=false;data.hasLastAltitude=false;
  }
  if (scenario=="cockpit_northamerica") {
    strcpy(data.target.number,"AF174");strcpy(data.callsign,"AFR174");data.source=micro_radar::flight::Source::Airframes;
    data.position.latitude=51.8;data.position.longitude=-87.8;data.position.trackDeg=220;
    data.position.hasAltitude=false;data.position.motionDerived=true;data.lastAltitudeAgeSec=14000;
  }
  std::vector<uint8_t> reliefBytes;
  if(argc>4){
    std::ifstream relief(argv[4],std::ios::binary);
    reliefBytes.assign(std::istreambuf_iterator<char>(relief),std::istreambuf_iterator<char>());
    assert(micro_radar::flight::validRelief(reliefBytes.data(),reliefBytes.size()));
    reliefBytes.back()^=1;
    assert(!micro_radar::flight::validRelief(reliefBytes.data(),reliefBytes.size()));
    reliefBytes.back()^=1;
    flight_atlas.relief=reliefBytes.data()+16;
  }
  if(scenario=="relief"){
    display_state.flightZoomPermille=8000;
    data.position.latitude=-32.8;data.position.longitude=-70.1;
    data.trailCount=0;
  }
  if(scenario=="times"){
    display_state.flightView=2;
    strcpy(data.originCity,"Montréal");strcpy(data.originCountry,"Canada");
    strcpy(data.destination,"SCL");strcpy(data.destinationCity,"Santiago");strcpy(data.destinationCountry,"Chili");
    strcpy(data.target.number,"AC52");
    strcpy(data.target.date,"2026-12-29");
    data.departedAt=micro_radar::flight::dateEpoch(data.target.date)+3600;
    data.arrivalEstimate=data.departedAt+7*3600;
  }
  if (scenario=="zoom") display_state.flightZoomPermille=4000;
  if (scenario=="estimated" || scenario=="estimate_long") {
    data.source=micro_radar::flight::Source::Airframes;
    data.position.motionDerived=true;
    fakeNow+=scenario=="estimated" ? 120000 : 1000000;
  }
  if (scenario=="stale") { data.phase=micro_radar::flight::Phase::Stale; display_state.wifiConnected=false; }
  if (scenario=="no_coverage") {
    data.hasPosition=false;data.trailCount=0;data.noPositionReported=true;
    data.phase=micro_radar::flight::Phase::NoPosition;
  }
  if (scenario=="idle" || scenario=="idle_local" || scenario=="idle_transition") {
    data.target.enabled=false;
  }
  drawFrame();
  if (!display_state.flightView) finishGlobe();
  assert(flight_cache_valid && flushCount);
  const auto initial=screen;
  const unsigned before=flushCount; drawFrame(); assert(flushCount==before);
  if (argc>2) writePreview(argv[2]);
  if (scenario=="idle" || scenario=="idle_local" || scenario=="idle_transition") {
    assert(flight_idle_active && !qrValid);
    assert(screen[240*480+10] && screen[240*480+470]);
    fakeNow+=20;drawFrame();assert(flushCount==before); // No redraw on age alone between animation ticks.
    fakeNow+=500;drawFrame();
    assert(screen!=initial && flight_idle_frames>=2);
    unsigned moved=0;
    for(int y=170;y<340;++y)for(int x=160;x<320;++x)
      if(screen[y*480+x]!=initial[y*480+x])++moved;
    assert(moved>100);
    if (scenario=="idle_transition") {
      data.target.enabled=true;drawFrame();finishGlobe();
      assert(!flight_idle_active && flight_globe_valid);
      data.arrivedAt=1797630000;drawFrame();assert(flight_idle_active);
      display_state.flightOpen=false;drawFrame();assert(!flight_cache_valid && !flight_idle_active);
      display_state.flightOpen=true;drawFrame();assert(flight_idle_active && !qrValid);
    }
  } else if (scenario=="estimated" || scenario=="estimate_long") {
    const auto observed=data.position;
    const auto beforePosition=micro_radar::flight::displayPosition(data,fakeNow);
    assert(beforePosition.estimated && !beforePosition.limited);
    assert(beforePosition.approximation==(scenario=="estimate_long"?2:1));
    fakeNow+=120000; drawFrame(); finishGlobe();
    const auto afterPosition=micro_radar::flight::displayPosition(data,fakeNow);
    assert(data.position.latitude==observed.latitude && data.position.longitude==observed.longitude);
    assert(afterPosition.position.longitude!=beforePosition.position.longitude && screen!=initial);
  } else if (scenario=="zoom_response") {
    const unsigned builds=flight_globe_builds;
    display_state.flightZoomPermille=2000;
    drawFrame();
    // The new geography must be visible in the first frame, while detailed
    // rendering is still running. Repeated taps must supersede that work.
    assert(flight_globe_view.zoom==2 && flight_globe_building && screen!=initial);
    if(argc>2)writePreview(argv[2]);
    for (const uint16_t zoom: {4000,2000,1000}) {
      display_state.flightZoomPermille=zoom;
      const auto previous=screen;
      drawFrame();
      assert(flight_globe_view.zoom==zoom/1000.f && screen!=previous);
      assert(flight_globe_building && flight_globe_builds==builds);
      assert(screen[0]==0 && screen[479*480]==0);
    }
    finishGlobe();
    assert(flight_globe_builds==builds+1 && screen==initial);
    const unsigned published=flushCount;
    drawFrame();assert(flushCount==published && !flight_globe_building);
  } else if (scenario=="zoom") {
    assert(flight_globe_view.zoom==4 && screen[0]==0 && screen[479]==0);
    display_state.flightZoomPermille=8000;drawFrame();finishGlobe();
    assert(flight_globe_view.zoom==8 && screen!=initial);
    assert(screen[0]==0 && screen[479*480]==0);
    const unsigned builds=flight_globe_builds;
    for(int i=0;i<80;++i) { fakeNow+=1000;drawFrame(); }
    assert(flight_globe_builds>builds); // A moving zoomed camera cannot starve publishing.
  } else if (scenario=="transitions") {
    display_state.setupOpen=true; drawFrame(); assert(screen!=initial && !flight_cache_valid);
    display_state.setupOpen=false; drawFrame(); finishGlobe(); assert(screen==initial && flight_cache_valid);
    display_state.flightView=1; drawFrame(); assert(screen!=initial);
    display_state.flightOpen=false; display_state.briefingOpen=true;
    drawFrame(); assert(briefing_cache_valid && !flight_cache_valid);
    display_state.briefingOpen=false; display_state.flightOpen=true;
    display_state.flightView=0; drawFrame(); finishGlobe();
    assert(!briefing_cache_valid && screen==initial);
    display_state.flightOpen=false; drawFrame(); assert(!flight_cache_valid);
    display_state.flightOpen=true; display_state.flightView=0; drawFrame(); finishGlobe(); assert(screen==initial);
    fakeNow+=1000; drawFrame(); assert(screen!=initial); // Position age keeps advancing.
  } else if (scenario=="globe_cache") {
    const unsigned builds=flight_globe_builds;
    fakeNow+=1000; drawFrame(); assert(flight_globe_builds==builds && !flight_globe_building);
    assert(flightLandCoverage(48.857,2.352)>0.99); // Paris is land.
    assert(flightLandCoverage(0,-30)<0.01); // Mid-Atlantic is ocean.
    const auto oldView=flight_globe_view;
    data.position.longitude+=30;
    drawFrame();
    assert(flight_globe_building && sameGlobeView(oldView,flight_globe_view));
    finishGlobe();
    assert(flight_globe_builds==builds+1 && !sameGlobeView(oldView,flight_globe_view));
    assert(screen!=initial);
    assert(screen[0]==0 && screen[479]==0 && screen[479*480]==0);
  }
}
