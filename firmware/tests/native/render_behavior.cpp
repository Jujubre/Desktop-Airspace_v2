#define MICRO_RADAR_NATIVE_RENDER
#include "../../../firmware_smoke/main.cpp"
#include "map/MapRaster.h"
#include "aircraft/CanadianOperatorNames.h"
#include "weather/WeatherTime.h"
#include <assert.h>
#include <chrono>
#include <string>
#include <vector>
#include <fstream>

uint32_t fakeNow = 0;
FakeSerial Serial;
std::vector<uint16_t> hostScreen(480 * 480);

void esp_lcd_panel_draw_bitmap(esp_lcd_panel_handle_t, int x0, int y0, int x1, int y1, const void* pixels) {
  assert(x0 >= 0 && y0 >= 0 && x1 <= 480 && y1 <= 480 && x1 > x0 && y1 > y0);
  const uint16_t* source = static_cast<const uint16_t*>(pixels);
  for (int y = y0; y < y1; ++y) {
    memcpy(hostScreen.data() + y * 480 + x0, source + (y - y0) * (x1 - x0), (x1 - x0) * sizeof(uint16_t));
  }
}

void initialize() {
  framebuffer = new uint16_t[480 * 480]{};
  static_framebuffer = new uint16_t[480 * 480]{};
  scene_framebuffer = new uint16_t[480 * 480]{};
  scene_build_framebuffer = new uint16_t[480 * 480]{};
  scene_build_state = new MicroRadarDisplayState{};
  dirty_framebuffer = new uint16_t[kDirtyBufferMaxPixels]{};
  flush_stripe = new uint16_t[480 * 12]{};
  static_cache_available = true;
  backlight_pwm_ready = true;
  display_state.rangeNm = 40;
  display_state.uiScale = display_state.aircraftIconScale = display_state.aircraftTextScale = 100;
  display_state.aircraftLabelSpacing = 28;
  display_state.labelBackplateOpacity = 50;
  display_state.aircraftLabelMode = 1;
  display_state.labelDensity = 10;
  display_state.wifiConnected = true;
  display_state.brightness = 240;
  display_state.waterColor = 0x345678;
  display_state.scopeOutsideColor = 0x081828;
  display_state.scopeBackgroundColor = 0x226644;
  display_state.labelColor = display_state.detailLabelColor = 0xFFFFFF;
  display_state.altitudeLabelColor = display_state.speedLabelColor = 0xFFFF00;
  display_state.aircraftColor = 0xF5EC00;
  display_state.sweepColor = 0x00CC88;
  display_state.sweepFadeWidthDeg = 24;
  display_state.sweepLineEnabled = true;
  display_state.rangeRingsEnabled = true;
  display_state.rangeRingThickness = 1;
}

void aircraft(unsigned count) {
  display_state.aircraftRendered = count;
  for (unsigned i = 0; i < count; ++i) {
    auto& ac = display_state.aircraft[i];
    ac.x = static_cast<int>(i % 8) * 50 - 175;
    ac.y = static_cast<int>(i / 8) * 50 - 125;
    ac.headingDeg = i * 25;
    ac.altitudeFt = 10000 + i * 100;
    ac.speedKt = 250;
    ac.iconType = 3;
    snprintf(ac.label, sizeof(ac.label), "TEST%02u", i);
  }
}

void completeScene() {
  for (unsigned i = 0; i < 110; ++i) {
    const uint32_t before = aircraft_steps;
    drawFrame();
    assert(aircraft_steps - before <= 1);
    if (scene_cache_valid && !scene_build_active && scene_cache_hash == aircraftLayerHash()) return;
    fakeNow += 16;
  }
  assert(false && "Aircraft scene did not complete");
}

void compareFreshFrame() {
  completeScene();
  const auto incremental = hostScreen;
  static_cache_valid = scene_cache_valid = previous_dynamic_rect_valid = false;
  previous_scene_rect = DirtyRect{};
  completeScene();
  for (size_t i = 0; i < hostScreen.size(); ++i) {
    if (incremental[i] != hostScreen[i]) {
      fprintf(stderr, "Frame mismatch rotation=%u brightness=%u angle=%.1f x=%zu y=%zu cached=%04x fresh=%04x\n",
              display_state.displayRotation, display_state.brightness, sweep_angle, i % 480, i / 480, incremental[i], hostScreen[i]);
      abort();
    }
  }
}

void briefingSample(micro_radar::BriefingSnapshot& data) {
  data.referenceEpoch=1797524663;data.receivedMs=fakeNow;data.revision=1;
  data.pireps.fetched=data.sigmets.fetched=true;
  data.pireps.checkedAt=data.sigmets.checkedAt=data.referenceEpoch;
  data.pireps.count=data.pireps.total=2;
  auto& first=data.pireps.reports[0];
  strcpy(first.id,"PIREP-1");strcpy(first.title,"Moderate turbulence");strcpy(first.detail,"PIREP / DH8D / TURB MOD");
  strcpy(first.altitude,"3000-4500 FT");strcpy(first.raw,"000 UACN10 CYQB 170436 UL UA /OV CYQB /TM 0434 /FLDURD /TP DH8D /TB MOD 030-045 /RM 8NM FINAL RWY24");
  first.hazard=micro_radar::BriefingHazard::Turbulence;first.severity=3;first.observedAt=data.referenceEpoch-24*60;
  first.distanceNm=62;first.bearingDeg=45;
  auto& second=data.pireps.reports[1];second=first;
  strcpy(second.id,"PIREP-2");strcpy(second.title,"Light icing");strcpy(second.altitude,"FL080");strcpy(second.detail,"PIREP / C172 / ICE LGT RIME");
  second.hazard=micro_radar::BriefingHazard::Icing;second.severity=2;second.observedAt=data.referenceEpoch-42*60;second.distanceNm=28;
}
void briefingPreview(const char* file) {
  FILE* out=fopen(file,"wb");assert(out);fprintf(out,"P6\n480 480\n255\n");
  for(int y=0;y<480;++y)for(int x=0;x<480;++x) {
    const uint16_t c=hostScreen[y*480+x];
    uint8_t rgb[]={static_cast<uint8_t>(((c>>11)&31)*255/31),static_cast<uint8_t>(((c>>5)&63)*255/63),static_cast<uint8_t>((c&31)*255/31)};
    if((x-240)*(x-240)+(y-240)*(y-240)>240*240)memset(rgb,0,3);
    fwrite(rgb,1,3,out);
  }
  fclose(out);
}

int main(int argc, char** argv) {
  assert(argc >= 2);
  const std::string scenario = argv[1];
  initialize();
  if (scenario == "incremental") {
    aircraft(48);
    for (unsigned rotation = 0; rotation < 4; ++rotation) {
      display_state.displayRotation = rotation;
      for (bool pwm : {true, false}) {
        backlight_pwm_ready = pwm;
        for (unsigned brightness : {80, 240, 255}) {
          display_state.brightness = brightness;
          for (unsigned step = 0; step < 12; ++step) {
            fakeNow += 120;
            sweep_angle = step * 30.0f + 7.0f;
            compareFreshFrame();
          }
        }
      }
    }
  } else if (scenario == "aircraft_changes") {
    aircraft(48);
    compareFreshFrame();
    for (unsigned count : {1, 0, 20, 48}) {
      fakeNow += 120;
      const uint32_t backgroundHash = staticLayerHash();
      aircraft(count);
      assert(backgroundHash == staticLayerHash());
      compareFreshFrame();
    }
  } else if (scenario == "scene_cache") {
    aircraft(48);
    completeScene();
    const uint32_t start = scene_redraws;
    for (unsigned i = 0; i < 100; ++i) {
      fakeNow += 16;
      sweep_angle = i * 3.6f;
      drawFrame();
    }
    assert(scene_redraws == start);
    for (unsigned i = 0; i < 100; ++i) {
      fakeNow += 16;
      display_state.aircraft[0].x = i / 3;
      sweep_angle += 1.0f;
      drawFrame();
    }
    assert(scene_redraws - start <= 15);
  } else if (scenario == "guided_setup") {
    display_state.setupOpen = display_state.initialSetup = true;
    display_state.wifiConnected = false;
    drawFrame();
    const auto start = hostScreen;
    display_state.setupActive = display_state.setupApReady = true;
    display_state.setupSecondsRemaining = 120;
    strcpy(display_state.setupIp, "192.168.4.1");
    drawFrame();
    assert(qrValid && !strcmp(qrPayload, "WIFI:T:nopass;S:DesktopAirspace-Setup;;"));
    const auto join = hostScreen;
    display_state.setupPhoneConnected = true;
    drawFrame();
    assert(hostScreen != join && qrValid && !strcmp(qrPayload, "http://192.168.4.1/"));
    display_state.setupPhoneConnected = false;
    drawFrame();
    assert(hostScreen == join);
    display_state.setupActive = display_state.setupApReady = false;
    display_state.wifiConnected = true;
    strcpy(display_state.stationIp, "0.0.0.0");
    drawFrame();
    assert(hostScreen == start);
    strcpy(display_state.stationIp, "192.168.1.90");
    drawFrame();
    assert(qrValid && !strcmp(qrPayload, "http://192.168.1.90/"));
    const auto connected = hostScreen;
    display_state.wifiConnected = false;
    drawFrame();
    assert(hostScreen == start);
    display_state.wifiConnected = true;
    strcpy(display_state.stationIp, "192.168.1.91");
    drawFrame();
    assert(hostScreen != connected && qrValid && !strcmp(qrPayload, "http://192.168.1.91/"));
  } else if (scenario == "setup_feedback") {
    display_state.setupOpen = true;
    display_state.setupActive = false;
    display_state.setupApReady = false;
    drawFrame();
    const auto closed = hostScreen;
    const auto closedHash = setup_cache_hash;
    display_state.setupActive = true;
    display_state.setupApReady = true;
    display_state.setupSecondsRemaining = 300;
    strcpy(display_state.setupIp, "192.168.4.1");
    drawFrame();
    assert(hostScreen != closed && setup_cache_hash != closedHash);
    const auto opened = hostScreen;
    const auto openedHash = setup_cache_hash;
    display_state.setupSecondsRemaining = 299;
    drawFrame();
    assert(hostScreen != opened && setup_cache_hash != openedHash);
    const auto countdown = hostScreen;
    drawFrame();
    assert(hostScreen == countdown); // Stable seconds do not change the frame.
    display_state.setupActive = false;
    display_state.setupApReady = false;
    display_state.setupSecondsRemaining = 0;
    display_state.setupIp[0] = 0;
    drawFrame();
    assert(hostScreen == closed);
  } else if (scenario == "page_transitions") {
    aircraft(4);
    compareFreshFrame();
    display_state.setupOpen = true;
    display_state.wifiConnecting = true;
    display_state.wifiConnected = false;
    strcpy(display_state.wifiSsid, "Home WiFi");
    strcpy(display_state.setupIp, "192.168.4.1");
    drawFrame();
    display_state.setupOpen = false;
    compareFreshFrame();
    display_state.detailOpen = true;
    display_state.aircraft[0].selected = true;
    drawFrame();
    display_state.detailOpen = false;
    compareFreshFrame();
  } else if (scenario == "moving_page_return") {
    aircraft(12);
    display_state.sweepLineEnabled = false;
    completeScene();
    for (bool setup : {true, false}) {
      // Enter with an unfinished scene, then let every aircraft move while
      // the full-screen page is visible.
      fakeNow += 120;
      display_state.aircraft[0].x += 1;
      drawFrame();
      display_state.setupOpen = setup;
      display_state.detailOpen = !setup;
      for (unsigned frame = 0; frame < 50; ++frame) {
        fakeNow += 100;
        for (unsigned i = 0; i < 12; ++i) ++display_state.aircraft[i].x;
        drawFrame();
      }
      display_state.setupOpen = display_state.detailOpen = false;
      drawFrame();
      assert(scene_build_active);
      for (unsigned i = 0; i < 12; ++i)
        assert(scene_build_state->aircraft[i].x == display_state.aircraft[i].x);
      compareFreshFrame();
    }
  } else if (scenario == "briefing_page" || scenario == "briefing_preview") {
    micro_radar::BriefingSnapshot data;briefingSample(data);
    micro_radar::weather::configureLocalZone("America/Montreal");
    display_state.briefing=&data;display_state.briefingOpen=true;display_state.weatherLocalTime=true;
    strcpy(display_state.weatherTimeZone,"America/Montreal");drawFrame();
    if(scenario=="briefing_preview") {
      assert(argc>=3);
      if(argc>3&&std::string(argv[3])=="raw")display_state.briefingRaw=true;
      if(argc>3&&std::string(argv[3])=="empty")display_state.briefingType=1;
      if(argc>3&&std::string(argv[3])=="failed"){display_state.briefingType=1;data.sigmets.failed=true;++data.revision;}
      drawFrame();briefingPreview(argv[2]);return 0;
    }
    const auto overview=hostScreen;const auto overviewHash=briefing_cache_hash;
    drawFrame();assert(hostScreen==overview&&briefing_cache_hash==overviewHash);
    display_state.briefingType=1;drawFrame();const auto empty=hostScreen;assert(empty!=overview);
    data.sigmets.failed=true;++data.revision;drawFrame();assert(hostScreen!=empty);
    data.sigmets.failed=false;data.sigmets.fetched=false;++data.revision;drawFrame();assert(hostScreen!=empty);
    display_state.briefingType=0;display_state.briefingRaw=true;
    for(unsigned i=0;i<12;++i)strcat(data.pireps.reports[0].raw," /RM ADDITIONAL REPORT DETAILS FOR PAGINATION");
    ++data.revision;assert(micro_radar::weather::reportPages(data.pireps.reports[0].raw)>1);
    drawFrame();const auto raw=hostScreen;assert(raw!=overview);
    display_state.briefingPage=1;drawFrame();assert(hostScreen!=raw);
    display_state.briefingRaw=false;display_state.briefingPage=0;display_state.briefingOpen=false;
    aircraft(12);compareFreshFrame();
  } else if (scenario == "weather_page") {
    aircraft(12);
    completeScene();
    display_state.weatherOpen=true;
    assert(micro_radar::weather::configureLocalZone("America/Montreal"));
    strcpy(display_state.weatherTimeZone,"America/Montreal");
    display_state.weatherLocalTime=true;
    auto& data=display_state.weather;
    data.hasMetar=data.hasTaf=true;
    strcpy(data.metarStation,"CYHU"); strcpy(data.tafStation,"CYUL");
    data.metarDistanceNm=3.4; data.tafDistanceNm=8.2;
    data.observedAt=1797202800; data.referenceEpoch=1797206400; data.receivedMs=fakeNow;
    data.tafFrom=1797206400; data.tafTo=1797292800;
    data.current.icon=micro_radar::WeatherIcon::PartlyCloudy;
    strcpy(data.current.description,"Partly cloudy"); strcpy(data.temperature,"8 C");
    strcpy(data.current.wind,"170/8G14 kt"); strcpy(data.current.visibility,"15 sm");
    strcpy(data.current.ceiling,"3500 ft"); strcpy(data.current.category,"VFR");
    strcpy(data.rawMetar,"METAR CYHU 132300Z 17008G14KT 15SM SCT020 OVC035 08/02 A3019 RMK SLP226");
    std::string taf="TAF CYUL 140000Z 1400/1506 16010KT P6SM OVC060 ";
    for (unsigned i=0;i<8;++i) taf+="TEMPO 1405/1408 P6SM -RA BKN030 OVC060 ";
    snprintf(data.rawTaf,sizeof(data.rawTaf),"%s",taf.c_str());
    data.forecastCount=6;
    for (unsigned i=0;i<6;++i) {
      auto& period=data.forecasts[i];
      period.from=data.tafFrom+i*7200; period.to=period.from+7200;
      strcpy(period.change,i==1 ? "TEMPO" : i==2 ? "PROB30" : "FROM");
      period.conditions.icon=i==1 ? micro_radar::WeatherIcon::Thunderstorm : i==2 ? micro_radar::WeatherIcon::Snow : micro_radar::WeatherIcon::Rain;
      strcpy(period.conditions.description,i==1 ? "Thunderstorms" : i==2 ? "Light snow" : "Light rain");
      strcpy(period.conditions.wind,"160/10 kt");
      strcpy(period.conditions.visibility,i==1 ? "2 sm" : "6+ sm");
      strcpy(period.conditions.ceiling,i==1 ? "800 ft" : "6000 ft");
      strcpy(period.conditions.category,i==1 ? "IFR" : "VFR");
    }
    const auto save=[&](const char* name) {
      if (argc<3) return;
      std::ofstream output(std::string(argv[2])+"/"+name,std::ios::binary);
      output<<"P6\n480 480\n255\n";
      for (uint16_t pixel:hostScreen) {
        const char rgb[]={static_cast<char>(((pixel>>11)&31)*255/31),
                          static_cast<char>(((pixel>>5)&63)*255/63),static_cast<char>((pixel&31)*255/31)};
        output.write(rgb,3);
      }
    };
    for (uint8_t rotation=0;rotation<4;++rotation) {
      display_state.displayRotation=rotation;
      drawFrame();
      const auto overview=hostScreen;
      const uint32_t transfers=full_flushes;
      for (unsigned i=0;i<10;++i) drawFrame();
      assert(hostScreen==overview && full_flushes==transfers);
      if (!rotation) save("weather-overview.ppm");
      display_state.weatherPage=1; drawFrame(); assert(hostScreen!=overview);
      display_state.weatherPage=0; drawFrame(); assert(hostScreen==overview);
      display_state.weatherView=2; drawFrame();
      const auto first=hostScreen;
      assert(first!=overview);
      if (!rotation) save("weather-taf.ppm");
      display_state.weatherScrollOffset=37; drawFrame(); assert(hostScreen!=first);
      const auto scrolled=hostScreen;
      const uint32_t scrollTransfers=full_flushes;
      drawFrame(); assert(hostScreen==scrolled && full_flushes==scrollTransfers);
      // Scrolling changes only report contents and the scrollbar at every rotation.
      for (int y=0;y<480;++y) for (int x=0;x<480;++x) {
        if (y>=128 && y<388) continue;
        int px=x, py=y;
        if (rotation==1) { px=479-y; py=x; }
        if (rotation==2) { px=479-x; py=479-y; }
        if (rotation==3) { px=y; py=479-x; }
        assert(hostScreen[py*480+px]==first[py*480+px]);
      }
      if (!rotation) save("weather-taf-scrolled.ppm");
      display_state.weatherScrollOffset=65535; drawFrame();
      const auto end=hostScreen;
      display_state.weatherScrollOffset=micro_radar::weather::reportMaxScroll(data.rawTaf);
      drawFrame(); assert(hostScreen==end);
      display_state.weatherScrollOffset=0; drawFrame(); assert(hostScreen==first);
      display_state.weatherView=display_state.weatherPage=0; drawFrame();
      assert(hostScreen==overview);
      display_state.setupOpen=true; drawFrame();
      display_state.setupOpen=false; drawFrame(); assert(hostScreen==overview);
    }
    display_state.weatherOpen=false;
    compareFreshFrame();
    display_state.displayRotation=0;
    display_state.weatherOpen=true;
    display_state.weather={}; display_state.wifiConnected=false;
    drawFrame();
    save("weather-offline.ppm");
    const auto offline=hostScreen;
    display_state.wifiConnected=true; drawFrame(); assert(hostScreen!=offline);
  } else if (scenario == "weather_symbols") {
    for (uint8_t style=0;style<3;++style) {
      display_state.fontStyle=style;
      for (const char symbol : {'+', '=', '%', '<', '>', '?'}) {
        std::fill(framebuffer,framebuffer+480*480,0x1234);
        char value[2] {symbol,0};
        drawText(230,230,value,0xFFFF,2);
        unsigned ink=0;
        for (int y=230;y<244;++y) for (int x=230;x<240;++x)
          ink+=framebuffer[y*480+x]!=0x1234;
        assert(ink>=12);
      }
    }
  } else if (scenario == "utf8_text") {
    using namespace micro_radar::text;
    char copied[8] = {};
    copy(copied, sizeof(copied), u8"QUÉBEC");
    assert(std::string(copied) == u8"QUÉBEC");
    char tiny[3] = {};
    copy(tiny, sizeof(tiny), u8"QÉ");
    assert(std::string(tiny) == "Q"); // Never leave half an accented letter.
    for (uint8_t style = 0; style < 3; ++style) {
      display_state.fontStyle = style;
      assert(textWidth(u8"QUÉBEC", 2) == textWidth("QUEBEC", 2));
      assert(textWidth(u8"QUE\u0301BEC", 2) == textWidth(u8"QUÉBEC", 2));
      assert(textWidthPercent(u8"QUÉBEC", 150) == textWidthPercent("QUEBEC", 150));
      for (const char* accented : {u8"É", u8"È", u8"Ê", u8"Ë", u8"À", u8"Â", u8"Ç", u8"Î", u8"Ï", u8"Ô", u8"Ù", u8"Û", u8"Ü", u8"é"}) {
        std::fill(framebuffer, framebuffer + 480 * 480, 0);
        drawText(100, 100, accented, 0xFFFF, 2);
        unsigned body = 0, accent = 0;
        for (int y = 94; y < 118; ++y) for (int x = 100; x < 110; ++x) {
          if (framebuffer[y * 480 + x]) {
            if (y < 100 || y >= 114) ++accent; else ++body;
          }
        }
        assert(body > 0 && accent > 0);
      }
      std::fill(framebuffer, framebuffer + 480 * 480, 0);
      drawText(100, 100, u8"QUÉBEC", 0xFFFF, 2);
      const std::vector<uint16_t> composed(framebuffer, framebuffer + 480 * 480);
      std::fill(framebuffer, framebuffer + 480 * 480, 0);
      drawText(100, 100, u8"QUE\u0301BEC", 0xFFFF, 2);
      assert(std::equal(composed.begin(), composed.end(), framebuffer));
      for (uint8_t scale : {100, 150, 220}) {
        std::fill(framebuffer, framebuffer + 480 * 480, 0);
        drawTextPercent(100, 100, u8"É", 0xFFFF, scale);
        unsigned accent = 0;
        for (int y = 90; y < 100; ++y) for (int x = 100; x < 120; ++x)
          accent += framebuffer[y * 480 + x] != 0;
        assert(accent > 0);
      }
    }
    for (const char* malformed : {"\xC3", "\xF0\x9F", "\x80", "\xE0\x80\x80"}) {
      const char* cursor = malformed;
      while (*cursor) assert(next(cursor) == '?');
    }
  } else if (scenario == "detail_scroll") {
    aircraft(1);
    auto& ac = display_state.aircraft[0];
    ac.selected = true;
    auto& details = display_state.selectedDetails;
    strcpy(ac.icao, "ABC123");
    strcpy(details.icao, ac.icao);
    strcpy(details.airline, u8"TRANSPORT AÉRIEN DU QUÉBEC INTERNATIONAL");
    strcpy(details.modelName, "DE HAVILLAND CANADA DHC-8-402 DASH 8 Q400");
    display_state.detailOpen = true;
    const auto saveDetail = [&](const char* name) {
      if (argc < 3) return;
      std::ofstream output(std::string(argv[2]) + "/" + name, std::ios::binary);
      output << "P6\n480 480\n255\n";
      for (uint16_t pixel : hostScreen) {
        const char rgb[] = {static_cast<char>(((pixel >> 11) & 31) * 255 / 31),
                           static_cast<char>(((pixel >> 5) & 63) * 255 / 63), static_cast<char>((pixel & 31) * 255 / 31)};
        output.write(rgb, 3);
      }
    };
    for (uint8_t rotation = 0; rotation < 4; ++rotation) for (bool pwm : {true, false}) {
      strcpy(ac.icao, "ABC123");
      strcpy(details.icao, ac.icao);
      display_state.displayRotation = rotation;
      backlight_pwm_ready = pwm;
      display_state.brightness = pwm ? 240 : 80;
      detail_cache_valid = false;
      fakeNow = 100;
      drawFrame();
      const auto initial = hostScreen;
      if (!rotation && pwm) saveDetail("detail-start.ppm");
      const uint32_t full = full_flushes;
      fakeNow += 1000;
      drawFrame();
      assert(hostScreen == initial && full_flushes == full);
      fakeNow += 400;
      drawFrame();
      assert(detail_scroll[0].offset > 0 && detail_scroll[1].offset > 0);
      assert(hostScreen != initial && full_flushes == full);
      if (!rotation && pwm) saveDetail("detail-scrolling.ppm");
      const auto partial = hostScreen;
      drawAircraftDetailPage();
      flushFullFrame();
      assert(hostScreen == partial); // Partial restore matches a fresh page.
      const auto startMs = detail_scroll[0].startedMs;
      ac.altitudeFt += 100;
      fakeNow += 100;
      drawFrame();
      assert(detail_scroll[0].startedMs == startMs); // Live telemetry cannot restart it.
      const int overflow = textWidth(details.airline, 2) + 1 - (kDetailValueRight - kDetailValueLeft);
      const uint32_t travel = (overflow * 1000UL + 35) / 36;
      fakeNow = startMs + 1200 + travel + 500;
      drawFrame();
      assert(detail_scroll[0].offset == overflow); // Entire suffix is visible.
      if (!rotation && pwm) saveDetail("detail-end.ppm");
      fakeNow = startMs + 2 * (1200 + travel);
      drawFrame();
      assert(detail_scroll[0].offset == 0);
      strcpy(ac.icao, "DEF456");
      strcpy(details.icao, ac.icao);
      drawFrame();
      assert(detail_scroll[0].startedMs == fakeNow && detail_scroll[0].offset == 0);
      display_state.setupOpen = true; drawFrame();
      fakeNow += 5000;
      display_state.setupOpen = false; drawFrame();
      assert(detail_scroll[0].offset == 0 && detail_scroll[0].startedMs == fakeNow);
      // All changed pixels remain inside the two value strips, including accents.
      const auto before = hostScreen;
      fakeNow += 1500; drawFrame();
      for (int y = 0; y < 480; ++y) for (int x = 0; x < 480; ++x) {
        int px = x, py = y;
        if (rotation == 1) { px = 479 - y; py = x; }
        if (rotation == 2) { px = 479 - x; py = 479 - y; }
        if (rotation == 3) { px = y; py = 479 - x; }
        const bool strip = x >= 200 && x < 418 && ((y >= 122 && y < 147) || (y >= 158 && y < 183));
        if (!strip) assert(before[py * 480 + px] == hostScreen[py * 480 + px]);
      }
    }
    strcpy(details.airline, u8"AIR QUÉBEC");
    strcpy(details.modelName, "A320");
    drawFrame();
    saveDetail("detail-short.ppm");
    const auto shortText = hostScreen;
    const uint32_t full = full_flushes, partial = partial_flushes;
    fakeNow += 20000; drawFrame();
    assert(hostScreen == shortText && full_flushes == full && partial_flushes == partial);
    // Longer values survive the display bridge, beyond the former 21/23-byte limits.
    assert(sizeof(details.airline) >= 128 && sizeof(details.modelName) >= 128);
  } else if (scenario == "model_scroll") {
    aircraft(1);
    auto& ac = display_state.aircraft[0];
    ac.selected = true;
    auto& details = display_state.selectedDetails;
    strcpy(ac.icao, "ABC123");
    strcpy(details.icao, ac.icao);
    strcpy(details.airline, "PRIVATE");
    strcpy(details.modelName, "BEECHCRAFT SUPER KING AIR 350");
    display_state.detailOpen = true;
    for (uint8_t style = 0; style < 3; ++style) {
      display_state.fontStyle = style;
      detail_cache_valid = false;
      fakeNow = 100;
      drawFrame();
      const auto initial = hostScreen;
      const uint32_t full = full_flushes;
      for (int frame = 1; frame <= 120; ++frame) {
        fakeNow = 100 + frame * 20;
        if (frame % 5 == 0) ++ac.x; // Production state refresh at 100 ms.
        drawFrame();
      }
      assert(detail_scroll[0].offset == 0);
      assert(detail_scroll[1].offset > 0);
      assert(hostScreen != initial);
      for (int y = 122; y < 147; ++y) for (int x = 0; x < 480; ++x)
        assert(initial[y * 480 + x] == hostScreen[y * 480 + x]);
      const int overflow = textWidth(details.modelName, 2) + 1 - (kDetailValueRight - kDetailValueLeft);
      assert(overflow > 0);
      const uint32_t travelMs = (overflow * 1000UL + 35) / 36;
      fakeNow = 100 + 1200 + travelMs + 500;
      drawFrame();
      assert(detail_scroll[1].offset == overflow);
      const auto end = hostScreen;
      drawAircraftDetailPage(); flushFullFrame();
      assert(hostScreen == end);
      assert(full_flushes > full); // Only the explicit fresh-page comparison flushes fully.
    }
  } else if (scenario == "detail_identity") {
    aircraft(1);
    auto& ac = display_state.aircraft[0];
    auto& details = display_state.selectedDetails;
    ac.selected = true;
    strcpy(ac.icao, "ABC123");
    strcpy(ac.airline, "SHORT NAME");
    strcpy(ac.modelName, "BE20");
    strcpy(details.icao, ac.icao);
    strcpy(details.airline, u8"TRANSPORT AÉRIEN DU QUÉBEC");
    strcpy(details.modelName, "BEECHCRAFT SUPER KING AIR 350");
    display_state.detailOpen = true;
    drawFrame();
    assert(std::string(detailScrollValue(ac, 1)) == details.modelName);
    const uint32_t hash = detail_cache_hash;
    // Changing only the formerly truncated suffix must invalidate the page.
    strcpy(details.modelName, "BEECHCRAFT SUPER KING AIR 360");
    drawFrame();
    assert(detail_cache_hash != hash);
    strcpy(ac.icao, "DEF456");
    drawFrame();
    assert(std::string(detailScrollValue(ac, 1)) == "BE20");
    assert(std::string(detailAirline(ac)) == "SHORT NAME");
    strcpy(details.icao, ac.icao);
    drawFrame();
    assert(std::string(detailScrollValue(ac, 1)) == details.modelName);
  } else if (scenario == "c_grtc_accents") {
    aircraft(1);
    auto& ac = display_state.aircraft[0];
    auto& details = display_state.selectedDetails;
    strcpy(ac.icao, "C0737D"); strcpy(ac.label, "C-GRTC");
    ac.selected = true; display_state.detailOpen = true;
    strcpy(details.icao, ac.icao);
    const char* damaged = "A ROCLUB DE MONTR AL INC. / MONTREAL FLYING CLUB INC.";
    micro_radar::text::copy(details.operatorName, sizeof(details.operatorName),
      micro_radar::operator_names::restore(ac.icao, damaged));
    assert(std::string(details.operatorName) == u8"AÉROCLUB DE MONTRÉAL INC. / MONTREAL FLYING CLUB INC.");
    for (uint8_t style = 0; style < 3; ++style) for (uint8_t rotation = 0; rotation < 4; ++rotation) {
      display_state.fontStyle = style; display_state.displayRotation = rotation;
      detail_cache_valid = false; drawFrame();
      const auto pixel = [&](int x, int y) {
        if (rotation == 1) return hostScreen[x * 480 + 479 - y];
        if (rotation == 2) return hostScreen[(479 - y) * 480 + 479 - x];
        if (rotation == 3) return hostScreen[(479 - x) * 480 + y];
        return hostScreen[y * 480 + x];
      };
      for (const char* prefix : {"A", u8"AÉROCLUB DE MONTR"}) {
        const int x = 200 + textWidth(prefix, 2);
        unsigned accent = 0, body = 0;
        for (int yy = 122; yy < 142; ++yy) for (int xx = x; xx < x + 10; ++xx) {
          const uint16_t ink = pixel(xx, yy);
          if (((ink >> 11) & 31) > 20 && ((ink >> 5) & 63) > 40 && (ink & 31) > 20) {
            if (yy < 128) ++accent; else ++body;
          }
        }
        if (!accent || !body) fprintf(stderr, "Accent missing style=%u rotation=%u prefix=%s x=%d accent=%u body=%u\n", style, rotation, prefix, x, accent, body);
        assert(accent > 0 && body > 0); // Both É letters survive the complete detail-page pipeline.
      }
      if (argc > 2 && !style && !rotation) {
        std::ofstream output(std::string(argv[2]) + "/c-grtc-accents.ppm", std::ios::binary);
        output << "P6\n480 480\n255\n";
        for (uint16_t p : hostScreen) {
          const char rgb[] = {static_cast<char>(((p >> 11) & 31) * 255 / 31),
                             static_cast<char>(((p >> 5) & 63) * 255 / 63), static_cast<char>((p & 31) * 255 / 31)};
          output.write(rgb, 3);
        }
      }
    }
  } else if (scenario == "pinch_overlay") {
    aircraft(48);
    sweep_angle=35;
    for (uint8_t rotation=0;rotation<4;++rotation) {
      display_state.displayRotation=rotation;
      for (bool pwm : {true,false}) {
        backlight_pwm_ready=pwm;
        display_state.brightness=pwm ? 240 : 80;
        completeScene();
        const auto baseline=hostScreen;
        const uint32_t misses=static_cache_misses, steps=aircraft_steps;
        const uint32_t mapHash=staticLayerHash(), skyHash=aircraftLayerHash();
        display_state.pinchActive=true;
        for (uint16_t range : {5,20,40,80,160,320}) {
          display_state.pinchRangeNm=range;
          drawFrame();
          assert(hostScreen!=baseline);
          assert(staticLayerHash()==mapHash && aircraftLayerHash()==skyHash);
          assert(static_cache_misses==misses && aircraft_steps==steps);
        }
        display_state.pinchActive=false;
        drawFrame();
        assert(hostScreen==baseline);
      }
    }
  } else if (scenario == "raster_zoom") {
    std::vector<uint16_t> image(480*480,0x1234);
    for (int y=198;y<=202;++y) for (int x=298;x<=302;++x) image[y*480+x]=0xABCD;
    display_state.mapEnabled=display_state.rasterBackgroundReady=true;
    display_state.rasterBackground=image.data();
    display_state.rasterBackgroundHash=123;
    display_state.rasterRangeNm=40;
    display_state.mapBrightness=100;
    display_state.sweepLineEnabled=display_state.rangeRingsEnabled=display_state.scopeEdgeEnabled=false;
    display_state.crosshairEnabled=display_state.cardinalLabelsEnabled=display_state.ordinalLabelsEnabled=false;
    const auto at=[&](int x,int y) {
      DirtyRect r; includeRect(&r,x,y,x+1,y+1); r=physicalRect(r);
      return hostScreen[r.y0*480+r.x0];
    };
    for (uint8_t rotation=0;rotation<4;++rotation) {
      display_state.displayRotation=rotation;
      display_state.rangeNm=40; completeScene(); assert(at(300,200)==0xABCD);
      display_state.rangeNm=20; completeScene();
      assert(at(360,160)==0xABCD && at(300,200)==0x1234);
      display_state.rangeNm=80; completeScene();
      assert(at(270,220)==0xABCD);
      assert(at(100,200)==rgb888To565(display_state.waterColor));
      // Publishing a replacement image must restore normal 1:1 sampling.
      display_state.rasterRangeNm=80;
      completeScene(); assert(at(300,200)==0xABCD);
      display_state.rasterRangeNm=40;
    }
    display_state.rasterBackground=nullptr;
  } else if (scenario == "route_feedback") {
    aircraft(1);
    display_state.detailOpen=true;
    auto& ac=display_state.aircraft[0];
    ac.selected=true; ac.routeCallsignValid=true;
    ac.routeLookupState=micro_radar::RouteLookupState::Loading;
    ac.routeLookupChangedMs=fakeNow;
    drawFrame(); const auto loading=hostScreen;
    fakeNow+=8000;
    drawFrame(); assert(hostScreen!=loading);
    const auto timedOut=hostScreen;
    const auto transfers=full_flushes;
    drawFrame(); assert(full_flushes==transfers && hostScreen==timedOut);
    ac.routeLookupState=micro_radar::RouteLookupState::NotFound;
    drawFrame(); assert(hostScreen!=timedOut);
    const auto missing=hostScreen;
    display_state.wifiConnected=false;
    drawFrame(); assert(hostScreen!=missing);
    display_state.wifiConnected=true;
    ac.routeLookupState=micro_radar::RouteLookupState::Ready;
    strcpy(ac.routeOrigin,"CYUL"); strcpy(ac.routeDestination,"LFPG");
    drawFrame(); assert(hostScreen!=missing);
  } else if (scenario == "map_crop") {
    using namespace micro_radar::map_raster;
    assert(sourceIndex(0, 0) == kMargin * kSourceSize + kMargin);
    assert(sourceIndex(479, 479) / kSourceSize == 527);
    for (unsigned y = 0; y < 480; ++y) {
      for (unsigned x = 0; x < 480; ++x) {
        const size_t source = sourceIndex(x, y);
        assert(source / kSourceSize >= 48 && source / kSourceSize < 528);
        assert(source % kSourceSize >= 48 && source % kSourceSize < 528);
      }
    }
    for (double lat : {-70.0, 0.0, 45.0, 70.0}) {
      for (uint16_t range : {5, 40, 320}) {
        const double zoom = zoomForRange(lat, range);
        const double mpp = 156543.03392 * cos(lat * M_PI / 180.0) / pow(2.0, zoom);
        assert(fabs(mpp * 232.0 - range * 1852.0) < 0.001);
      }
    }
  } else if (scenario == "blend_accuracy") {
    uint32_t random = 0xABCDEF;
    const auto next = [&]() { random = random * 1664525U + 1013904223U; return random; };
    for (unsigned i = 0; i < 50000; ++i) {
      const uint16_t bg = next(), fg = next();
      const uint8_t alpha = next();
      const uint16_t actual = blend565(bg, fg, alpha);
      for (unsigned channel = 0; channel < 3; ++channel) {
        const unsigned shift = channel == 0 ? 11 : channel == 1 ? 5 : 0;
        const unsigned mask = channel == 1 ? 63 : 31;
        const int expected = (((bg >> shift) & mask) * (255-alpha) + ((fg >> shift) & mask) * alpha) / 255;
        assert(abs(static_cast<int>((actual >> shift) & mask) - expected) <= 1);
      }
      assert(blend565(bg, fg, 0) == bg && blend565(bg, fg, 255) == fg);
    }
  } else if (scenario == "triangle_spans") {
    uint32_t random = 98765;
    const auto coordinate = [&]() { random = random * 1664525U + 1013904223U; return static_cast<int>(random % 580) - 50; };
    for (unsigned i = 0; i < 80; ++i) {
      const int x0 = coordinate(), y0 = coordinate(), x1 = coordinate(), y1 = coordinate(), x2 = coordinate(), y2 = coordinate();
      std::fill(framebuffer, framebuffer + 480*480, 0x1234);
      drawFilledTriangleAlpha(x0, y0, x1, y1, x2, y2, 0xEEFF, 57);
      const bool degenerate = edge(x0, y0, x1, y1, x2, y2) == 0;
      for (int y = 0; y < 480; ++y) for (int x = 0; x < 480; ++x) {
        const int e0 = edge(x0, y0, x1, y1, x, y), e1 = edge(x1, y1, x2, y2, x, y), e2 = edge(x2, y2, x0, y0, x, y);
        const bool inside = !degenerate && ((e0 >= 0 && e1 >= 0 && e2 >= 0) || (e0 <= 0 && e1 <= 0 && e2 <= 0));
        assert(framebuffer[y*480+x] == (inside ? blend565(0x1234, 0xEEFF, 57) : 0x1234));
      }
    }
  } else if (scenario == "highlight_matching") {
    using namespace micro_radar;
    assert(aircraftMatchesHighlight(" aca123 ", "ACA123   ", "ABC123", "C-FABC"));
    assert(aircraftMatchesHighlight("abc123", "OTHER", "ABC123", "C-FABC"));
    assert(aircraftMatchesHighlight("c-fabc", "OTHER", "ABC123", " C-FABC "));
    assert(aircraftMatchesHighlight("REG1234567", "OTHER", "ABC123", "REG1234567"));
    assert(!aircraftMatchesHighlight("", "", "", ""));
    assert(!aircraftMatchesHighlight("  ", "  ", "", ""));
    assert(!aircraftMatchesHighlight("ACA12", "ACA123", "ABC123", "C-FABC"));
    assert(!aircraftMatchesHighlight("ACA1234567", "ACA12345", "ABC123", "C-FABC"));
    assert(!aircraftMatchesHighlight("ACA123", "ACA1234", "ABC123", "C-FABC"));
    assert(!aircraftIdentifierEquals(nullptr, "ABC"));
    assert(!aircraftIdentifierEquals("ABC", nullptr));
  } else if (scenario == "highlight_cache") {
    aircraft(3);
    display_state.sweepLineEnabled = false;
    display_state.aircraftLabelMode = 3;
    strcpy(display_state.aircraft[0].icao, "ABC123");
    strcpy(display_state.aircraft[0].registration, "REG1234567");
    completeScene();
    const auto baseline = hostScreen;
    const uint32_t mapHash = staticLayerHash();
    const uint32_t aircraftHash = aircraftLayerHash();
    strcpy(display_state.highlightCallsign, "test00");
    display_state.highlightColor = 0xFF00FF;
    assert(aircraftLayerHash() != aircraftHash && staticLayerHash() == mapHash);
    fakeNow += 120;
    completeScene();
    const auto pink = hostScreen;
    assert(pink != baseline);
    for (int y = 0; y < 480; ++y) for (int x = 0; x < 480; ++x) {
      if (pink[y*480+x] != baseline[y*480+x]) {
        assert(abs(x - (240 + display_state.aircraft[0].x)) <= 30);
        assert(abs(y - (240 + display_state.aircraft[0].y)) <= 30);
      }
    }
    display_state.highlightColor = 0x00FFFF;
    fakeNow += 120;
    completeScene();
    assert(hostScreen != pink);
    display_state.highlightCallsign[0] = '\0';
    fakeNow += 120;
    completeScene();
    assert(hostScreen == baseline);
    display_state.highlightColor = 0xFF00FF;
    strcpy(display_state.highlightCallsign, " abc123 ");
    fakeNow += 120;
    completeScene();
    assert(hostScreen == pink);
    strcpy(display_state.highlightCallsign, "REG1234567");
    fakeNow += 120;
    completeScene();
    assert(hostScreen == pink);
    display_state.aircraft[0].emergencyActive = true;
    fakeNow += 120;
    completeScene();
    const auto emergency = hostScreen;
    display_state.highlightCallsign[0] = '\0';
    fakeNow += 120;
    completeScene();
    assert(hostScreen == emergency);
    display_state.aircraft[0].emergencyActive = false;
    display_state.aircraft[0].stale = true;
    fakeNow += 120;
    completeScene();
    const auto stale = hostScreen;
    strcpy(display_state.highlightCallsign, "TEST00");
    fakeNow += 120;
    completeScene();
    assert(hostScreen == stale);
  } else if (scenario == "highlight_mid_build") {
    aircraft(48);
    completeScene();
    strcpy(display_state.highlightCallsign, "TEST00");
    display_state.highlightColor = 0xFF00FF;
    fakeNow += 120;
    drawFrame();
    assert(scene_build_active);
    strcpy(display_state.highlightCallsign, "TEST01");
    display_state.highlightColor = 0x00FFFF;
    completeScene();
    assert(strcmp(scene_build_state->highlightCallsign, "TEST01") == 0);
    assert(scene_build_state->highlightColor == 0x00FFFF);
    strcpy(display_state.highlightCallsign, "TEST02");
    fakeNow += 120;
    for (unsigned i = 0; i < 100 && !scene_build_publishing; ++i) {
      drawFrame();
      fakeNow += 16;
    }
    assert(scene_build_publishing);
    strcpy(display_state.highlightCallsign, "TEST03");
    display_state.highlightColor = 0xFF0000;
    completeScene();
    assert(strcmp(scene_build_state->highlightCallsign, "TEST03") == 0);
    compareFreshFrame();
  } else if (scenario == "highlight_revert") {
    aircraft(48);
    display_state.sweepLineEnabled = false;
    completeScene();
    const auto baseline = hostScreen;
    const uint32_t baselineHash = aircraftLayerHash();
    strcpy(display_state.highlightCallsign, "TEST00");
    display_state.highlightColor = 0xFF00FF;
    fakeNow += 120;
    for (unsigned i = 0; i < 100 && !scene_build_publishing; ++i) {
      drawFrame();
      fakeNow += 16;
    }
    assert(scene_build_publishing);
    for (unsigned i = 0; i < 5; ++i) { drawFrame(); fakeNow += 16; }
    assert(scene_publish_row > 0 && hostScreen != baseline);
    memset(display_state.highlightCallsign, 0, sizeof(display_state.highlightCallsign));
    display_state.highlightColor = 0;
    assert(aircraftLayerHash() == baselineHash);
    fakeNow += 120;
    completeScene();
    assert(hostScreen == baseline && !scene_refresh_required);
  } else if (scenario == "preview") {
    assert(argc == 3);
    display_state.setupOpen = true;
    display_state.wifiConnected = false;
    display_state.wifiConnecting = true;
    display_state.savedWifiAvailable = true;
    display_state.setupActive = true;
    display_state.setupSecondsRemaining = 299;
    display_state.setupApReady = true;
    strcpy(display_state.wifiSsid, "Maison");
    strcpy(display_state.setupIp, "192.168.4.1");
    drawFrame();
    FILE* file = fopen(argv[2], "wb");
    assert(file);
    fprintf(file, "P6\n480 480\n255\n");
    for (int y = 0; y < 480; ++y) for (int x = 0; x < 480; ++x) {
      const uint16_t c = hostScreen[y * 480 + x];
      uint8_t rgb[] = {static_cast<uint8_t>(((c >> 11) & 31) * 255 / 31), static_cast<uint8_t>(((c >> 5) & 63) * 255 / 63), static_cast<uint8_t>((c & 31) * 255 / 31)};
      if ((x-240)*(x-240)+(y-240)*(y-240) > 240*240) memset(rgb, 0, 3);
      fwrite(rgb, 1, 3, file);
    }
    fclose(file);
  } else {
    assert(false && "Unknown scenario");
  }
}
