#include "ui/RadarUi.h"
#include "text/Utf8.h"
#include "aircraft/CanadianOperatorNames.h"
#include "ui/TouchGesture.h"
#include "weather/WeatherFormat.h"
#include "weather/WeatherTime.h"
#include "briefing/BriefingFormat.h"
#include <esp_heap_caps.h>

#include "aircraft/AircraftTypeIconDb.h"
#include "display/SpotpearSmokeDisplay.h"
#include "geo/Geo.h"

#include <Wire.h>
#include <WiFi.h>
#include <string.h>

namespace micro_radar {

namespace {
constexpr uint8_t kGt911AddrPrimary = 0x5D;
constexpr uint8_t kGt911AddrAlt = 0x14;
constexpr uint16_t kGt911StatusReg = 0x814E;
constexpr uint16_t kGt911Point1Reg = 0x814F;
constexpr int kTouchSda = 15;
constexpr int kTouchScl = 7;
constexpr int kTouchInt = 16;
constexpr int kScreenCenter = 240;
constexpr int kRadarRadius = 232;
constexpr int kRangeLabelX0 = 190;
constexpr int kRangeLabelX1 = 290;
constexpr int kRangeLabelY0 = 418;
constexpr int kRangeLabelY1 = 462;
constexpr uint32_t kTouchPollMs = 12;
constexpr uint32_t kRenderFrameMs = 16;
constexpr uint32_t kAircraftStateMs = 100;
constexpr uint32_t kTapDebounceMs = 120;
constexpr uint32_t kMaxTapDurationMs = 900;

uint8_t touchAddr = kGt911AddrPrimary;
bool touchStarted = false;
int touchSda = kTouchSda;
int touchScl = kTouchScl;
uint8_t lastTouchStatus = 0;
bool lastTouchStatusReadOk = false;

bool gt911WriteReg(uint8_t addr, uint16_t reg, uint8_t value) {
  Wire.beginTransmission(addr);
  Wire.write(static_cast<uint8_t>(reg >> 8));
  Wire.write(static_cast<uint8_t>(reg & 0xFF));
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

bool gt911Read(uint8_t addr, uint16_t reg, uint8_t* data, size_t len) {
  Wire.beginTransmission(addr);
  Wire.write(static_cast<uint8_t>(reg >> 8));
  Wire.write(static_cast<uint8_t>(reg & 0xFF));
  if (Wire.endTransmission(false) != 0) return false;
  const uint8_t got = Wire.requestFrom(addr, static_cast<uint8_t>(len));
  if (got != len) return false;
  for (size_t i = 0; i < len; ++i) data[i] = Wire.read();
  return true;
}

bool probeAddress(uint8_t addr) {
  Wire.beginTransmission(addr);
  return Wire.endTransmission() == 0;
}

void scanTouchBus() {
  Serial.print("I2C scan:");
  bool any = false;
  for (uint8_t addr = 1; addr < 0x7F; ++addr) {
    if (probeAddress(addr)) {
      Serial.printf(" 0x%02X", addr);
      any = true;
    }
  }
  Serial.println(any ? "" : " none");
}

bool beginTouchOnPins(int sda, int scl) {
  Wire.end();
  Wire.begin(sda, scl);
  Wire.setClock(100000);
  delay(80);
  if (probeAddress(kGt911AddrPrimary)) {
    touchAddr = kGt911AddrPrimary;
    touchSda = sda;
    touchScl = scl;
    return true;
  }
  if (probeAddress(kGt911AddrAlt)) {
    touchAddr = kGt911AddrAlt;
    touchSda = sda;
    touchScl = scl;
    return true;
  }
  return false;
}

void configureMultitouch() {
  uint8_t number=0;
  if (!gt911Read(touchAddr,0x804C,&number,1)) {
    Serial.println("GT911 multitouch: configuration unavailable");
    return;
  }
  unsigned limit=number&0x0F;
  if (limit==1) {
    uint8_t config[186] {};
    bool readOk=true;
    for (unsigned offset=0;offset<sizeof(config);offset+=32) {
      const size_t count=min<size_t>(32,sizeof(config)-offset);
      if (!gt911Read(touchAddr,0x8047+offset,config+offset,count)) { readOk=false; break; }
    }
    const uint8_t previousChecksum=config[184];
    if (readOk && prepareGt911TwoContacts(config,sizeof(config))) {
      const bool written=gt911WriteReg(touchAddr,0x804C,config[5]) &&
                         gt911WriteReg(touchAddr,0x80FF,config[184]) &&
                         gt911WriteReg(touchAddr,0x8100,1);
      delay(20);
      uint8_t verified=0;
      if (written && gt911Read(touchAddr,0x804C,&verified,1) && (verified&0x0F)>=2) {
        limit=verified&0x0F;
      } else {
        // Keep the original calibration if applying this one field failed.
        gt911WriteReg(touchAddr,0x804C,number);
        gt911WriteReg(touchAddr,0x80FF,previousChecksum);
        gt911WriteReg(touchAddr,0x8100,1);
        delay(20);
      }
    }
  }
  Serial.printf("GT911 multitouch: configured=%u pinch=%s\n",limit,limit>=2 && limit<=5 ? "ready" : "unavailable");
}

// -1: no new sample; -2: transport/invalid data; zero: actual release.
int readTouchFrame(TouchFrame* frame) {
  if (!touchStarted || !frame) return -1;
  uint8_t status=0;
  if (!gt911Read(touchAddr,kGt911StatusReg,&status,1)) {
    const uint8_t alt=touchAddr==kGt911AddrPrimary ? kGt911AddrAlt : kGt911AddrPrimary;
    if (!gt911Read(alt,kGt911StatusReg,&status,1)) return -2;
    touchAddr=alt;
  }
  lastTouchStatus=status;
  lastTouchStatusReadOk=true;
  if (!(status&0x80)) return -1;
  const uint8_t count=status&0x0F;
  uint8_t records[5*8] {};
  const bool readOk=count<=5 && (!count || gt911Read(touchAddr,kGt911Point1Reg,records,count*8));
  const bool acknowledged=gt911WriteReg(touchAddr,kGt911StatusReg,0);
  if (!readOk || !acknowledged || !decodeGt911Frame(status,records,count*8,frame)) return -2;
  return frame->count;
}

TouchPoint transformTouch(uint16_t rawX, uint16_t rawY, uint8_t variant) {
  switch (variant) {
    case 1: return {rawY, rawX};
    case 2: return {static_cast<uint16_t>(479 - rawX), rawY};
    case 3: return {rawX, static_cast<uint16_t>(479 - rawY)};
    case 4: return {static_cast<uint16_t>(479 - rawX), static_cast<uint16_t>(479 - rawY)};
    case 5: return {static_cast<uint16_t>(479 - rawY), rawX};
    case 6: return {rawY, static_cast<uint16_t>(479 - rawX)};
    case 7: return {static_cast<uint16_t>(479 - rawY), static_cast<uint16_t>(479 - rawX)};
    default: return {rawX, rawY};
  }
}

bool inCircle(int x, int y) {
  const int dx = x - kScreenCenter;
  const int dy = y - kScreenCenter;
  return dx * dx + dy * dy <= kRadarRadius * kRadarRadius;
}

bool inRangeLabel(int x, int y) {
  return x >= kRangeLabelX0 && x <= kRangeLabelX1 && y >= kRangeLabelY0 && y <= kRangeLabelY1;
}

TouchPoint mapTouchPoint(uint16_t rawX, uint16_t rawY) {
  return transformTouch(rawX, rawY, 0);
}

void copyLabel(char* out, const String& value) {
  size_t n = value.length();
  if (n > 8) n = 8;
  for (size_t i = 0; i < n; ++i) out[i] = value[i];
  out[n] = '\0';
}

void copyText(char* out, size_t outSize, const char* value) {
  text::copy(out, outSize, value);
}

void copyText(char* out, size_t outSize, const String& value) {
  copyText(out, outSize, value.c_str());
}

bool isEmergencyAircraft(const Aircraft& aircraft) {
  if (aircraft.emergency.available() && !aircraft.emergency.value.isEmpty() && aircraft.emergency.value != "none") return true;
  if (!aircraft.squawk.available()) return false;
  const String squawk = aircraft.squawk.value;
  return squawk == "7500" || squawk == "7600" || squawk == "7700";
}

bool startsWithAny(const String& value, const char* const* prefixes, size_t count) {
  for (size_t i = 0; i < count; ++i) {
    if (value.startsWith(prefixes[i])) return true;
  }
  return false;
}

uint8_t classifyAircraftIcon(const Aircraft& aircraft) {
  String type = aircraft.typeCode.available() ? aircraft.typeCode.value : "";
  type.trim();
  type.toUpperCase();
  String model = aircraft.modelName.available() ? aircraft.modelName.value : "";
  model.trim();
  model.toUpperCase();
  String callsign = aircraft.callsign.available() ? aircraft.callsign.value : "";
  callsign.trim();
  callsign.toUpperCase();
  const String combined = type + " " + model;

  if (combined.indexOf("GULFSTREAM") >= 0 || combined.indexOf("G200") >= 0 || combined.indexOf("CITATION") >= 0 ||
      combined.indexOf("CHALLENGER") >= 0 || combined.indexOf("FALCON") >= 0 || combined.indexOf("LEARJET") >= 0 ||
      combined.indexOf("PHENOM") >= 0 || combined.indexOf("HAWKER") >= 0) {
    return aircraft_type_icon_db::kIconNarrowJet;
  }

  if (!type.isEmpty()) {
    const uint8_t dbIcon = aircraft_type_icon_db::lookup(type);
    if (dbIcon != aircraft_type_icon_db::kIconNotFound && dbIcon != aircraft_type_icon_db::kIconUnknown) return dbIcon;
  }

  static const char* const fourEngineHeavyPrefixes[] = {"A34", "A38", "B74", "A124", "A225", "IL9", "IL96"};
  if (startsWithAny(type, fourEngineHeavyPrefixes, sizeof(fourEngineHeavyPrefixes) / sizeof(fourEngineHeavyPrefixes[0])) ||
      combined.indexOf("747") >= 0 || combined.indexOf("A340") >= 0 || combined.indexOf("A380") >= 0 ||
      combined.indexOf("IL-96") >= 0 || combined.indexOf("AN-124") >= 0 || combined.indexOf("AN-225") >= 0) {
    return aircraft_type_icon_db::kIconHeavyJet;
  }
  static const char* const widebodyTwinPrefixes[] = {"A33", "A35", "B76", "B77", "B78"};
  if (startsWithAny(type, widebodyTwinPrefixes, sizeof(widebodyTwinPrefixes) / sizeof(widebodyTwinPrefixes[0])) ||
      combined.indexOf("767") >= 0 || combined.indexOf("777") >= 0 || combined.indexOf("787") >= 0 ||
      combined.indexOf("A330") >= 0 || combined.indexOf("A350") >= 0) {
    return aircraft_type_icon_db::kIconNarrowJet;
  }

  static const char* const narrowPrefixes[] = {"A31", "A32", "B73", "B75", "BCS", "E19", "E29", "MD8", "MD9"};
  if (startsWithAny(type, narrowPrefixes, sizeof(narrowPrefixes) / sizeof(narrowPrefixes[0])) || combined.indexOf("737") >= 0 ||
      combined.indexOf("A320") >= 0 || combined.indexOf("A321") >= 0 || combined.indexOf("A319") >= 0 ||
      combined.indexOf("EMBRAER 190") >= 0 || combined.indexOf("E190") >= 0) {
    return aircraft_type_icon_db::kIconNarrowJet;
  }

  static const char* const regionalPrefixes[] = {"CRJ", "E13", "E14", "E17", "E18", "E19", "AT4", "AT5", "AT7", "DH8", "SF3"};
  if (startsWithAny(type, regionalPrefixes, sizeof(regionalPrefixes) / sizeof(regionalPrefixes[0])) || combined.indexOf("CRJ") >= 0 ||
      combined.indexOf("DASH") >= 0 || combined.indexOf("ATR") >= 0 || combined.indexOf("EMBRAER") >= 0) {
    return aircraft_type_icon_db::kIconRegionalJet;
  }

  static const char* const twinPropPrefixes[] = {"BE2", "B350", "C30", "C40", "C42", "P06", "PA3", "PA4", "PAY", "AC", "MU2"};
  if (startsWithAny(type, twinPropPrefixes, sizeof(twinPropPrefixes) / sizeof(twinPropPrefixes[0])) || combined.indexOf("TWIN") >= 0 ||
      combined.indexOf("KING AIR") >= 0 || combined.indexOf("BARON") >= 0 || combined.indexOf("P2006") >= 0 ||
      combined.indexOf("CHEYENNE") >= 0 || combined.indexOf("TURBO COMMANDER") >= 0) {
    return aircraft_type_icon_db::kIconTwinProp;
  }

  static const char* const propPrefixes[] = {"A22", "A210", "BLSA", "C15", "C16", "C17", "C18", "C20", "C21", "C22", "C23", "C72",
                                             "CH60", "CH65", "CH70", "CH75", "CT", "DA2", "DA4", "DV20", "EV97", "FK9", "JAB",
                                             "LA4", "MCR", "P20", "P28", "P32", "P46", "P66", "P92", "PISI", "RALL", "SIRA",
                                             "SIR2", "SIR3", "SIRA", "SR2", "STCH", "TEXA", "TL20", "ULAC", "VFOX", "VL3", "WT9"};
  if (startsWithAny(type, propPrefixes, sizeof(propPrefixes) / sizeof(propPrefixes[0])) || combined.indexOf("CESSNA") >= 0 ||
      combined.indexOf("PIPER") >= 0 || combined.indexOf("CIRRUS") >= 0 || combined.indexOf("DIAMOND") >= 0 ||
      combined.indexOf("FLY SYNTHESIS") >= 0 || combined.indexOf("TEXAN") >= 0 || combined.indexOf("LIGHT SPORT") >= 0 ||
      combined.indexOf("ULTRALIGHT") >= 0 || combined.indexOf("EVEKTOR") >= 0 || combined.indexOf("EV-97") >= 0 ||
      combined.indexOf("EUROSTAR") >= 0 || combined.indexOf("SPORTSTAR") >= 0 || combined.indexOf("TECNAM") >= 0 ||
      combined.indexOf("JABIRU") >= 0 || combined.indexOf("ZENITH") >= 0 || combined.indexOf("SAVANNAH") >= 0 ||
      combined.indexOf("AEROPRAKT") >= 0 || combined.indexOf("FLIGHT DESIGN") >= 0 || combined.indexOf("SKYRANGER") >= 0) {
    return aircraft_type_icon_db::kIconProp;
  }

  if (type.isEmpty() && model.isEmpty()) {
    static const char* const airlinePrefixes[] = {"AAL", "AAR", "ACA", "AFR", "AIC", "AIZ", "BAW", "BER", "CFG", "DAL", "DLH", "EIN",
                                                  "ELY", "ETD", "EZY", "IBE", "ISR", "KLM", "QTR", "RYR", "SAS", "SWR", "THY", "UAL",
                                                  "UAE", "VIR", "WZZ"};
    if (startsWithAny(callsign, airlinePrefixes, sizeof(airlinePrefixes) / sizeof(airlinePrefixes[0]))) return aircraft_type_icon_db::kIconNarrowJet;
    const double speed = aircraft.groundSpeedKt.available() ? aircraft.groundSpeedKt.value : 0.0;
    const int32_t altitude = aircraft.baroAltitudeFt.available() ? aircraft.baroAltitudeFt.value :
                             aircraft.geomAltitudeFt.available() ? aircraft.geomAltitudeFt.value : 0;
    if (speed > 0.0 && speed <= 175.0 && altitude < 14000) return aircraft_type_icon_db::kIconProp;
    if (speed > 0.0 && speed <= 250.0 && altitude < 20000) return aircraft_type_icon_db::kIconRegionalJet;
  }

  return aircraft_type_icon_db::kIconNarrowJet;
}
uint8_t cachedAircraftIcon(const Aircraft& aircraft, uint16_t slot) {
  struct Entry {
    String icao, type, model, callsign;
    uint8_t icon {0};
    bool valid {false};
  };
  static Entry entries[MICRO_RADAR_MAX_DISPLAY_AIRCRAFT];
  Entry& entry = entries[slot];
  const String empty;
  const String& type = aircraft.typeCode.available() ? aircraft.typeCode.value : empty;
  const String& model = aircraft.modelName.available() ? aircraft.modelName.value : empty;
  const String& callsign = aircraft.callsign.available() ? aircraft.callsign.value : empty;
  if (!entry.valid || entry.icao != aircraft.icao24 || entry.type != type || entry.model != model || entry.callsign != callsign) {
    entry.icao = aircraft.icao24;
    entry.type = type;
    entry.model = model;
    entry.callsign = callsign;
    entry.icon = classifyAircraftIcon(aircraft);
    entry.valid = true;
  }
  return entry.icon;
}
}  // namespace

bool RadarUi::begin(RadarEngine* radar, ConfigManager* config, MapPackageManager* maps, WifiSetup* wifi, WeatherService* weather, BriefingService* briefing, FlightService* flight, RemoteControlService* remote) {
  radar_ = radar;
  config_ = config;
  maps_ = maps;
  wifi_ = wifi;
  weather_ = weather;
  flight_ = flight;
  remote_ = remote;
  briefing_ = briefing;
  briefingSnapshot_=static_cast<BriefingSnapshot*>(heap_caps_calloc(1,sizeof(BriefingSnapshot),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
  microRadarSmokeBegin();
  pinMode(kTouchInt, INPUT_PULLUP);
  const int buses[][2] = {
      {kTouchSda, kTouchScl},
      {6, 7},
      {7, 15},
      {15, 6},
  };
  for (const auto& bus : buses) {
    if (beginTouchOnPins(bus[0], bus[1])) {
      touchStarted = true;
      break;
    }
  }
  if (!touchStarted) scanTouchBus();
  else configureMultitouch();
  Serial.printf("GT911 touch: %s at 0x%02X SDA=%d SCL=%d INT=%d\n", touchStarted ? "ready" : "not detected", touchAddr, touchSda,
                touchScl, kTouchInt);
  return true;
}

void RadarUi::tick() {
  static uint32_t lastSmokeFrameMs = 0;
  static uint32_t lastStateMs = 0;
  static uint32_t lastStateMapRevision = 0, cachedMapRevision = 0;
  static uint32_t lastTouchDiagMs = 0;
  static double cachedMapLat = 999.0;
  static double cachedMapLon = 999.0;
  static uint16_t cachedMapRange = 0;
  static double rasterLat=999.0, rasterLon=999.0;
  static MapStyle rasterStyle=MapStyle::DarkMatter;
  static bool cachedMapEnabled = false;
  static bool cachedAirportsEnabled = false;
  static uint32_t lastMapProjectMs = 0;
  static uint16_t cachedMapSegmentCount = 0;
  static uint8_t cachedMapPointCount = 0;
  static std::vector<Aircraft> aircraftSnapshot;
  static MicroRadarDisplaySegment cachedMapSegments[MICRO_RADAR_MAX_DISPLAY_MAP_SEGMENTS];
  static MicroRadarDisplayMapPoint cachedMapPoints[MICRO_RADAR_MAX_DISPLAY_MAP_POINTS];
  const uint32_t now = millis();
  static flight::Snapshot followed;
  static uint32_t lastFlightMs=0;
  if (flight_ && (!lastFlightMs || now-lastFlightMs>=250)) {
    lastFlightMs=now;
    flight_->snapshot(&followed);
    flightConfigured_=followed.target.enabled;
    flightIdle_=flight::idleDisplay(followed);
    const String key=String(followed.target.number)+"/"+followed.target.date+"/"+followed.target.callsign;
    if (flightKey_!=key || !flightConfigured_) { flightAutoOpened_=false; flightKey_=key; }
    if(flightAutoReturn_.update(followed)) {
      if(flightOpen_) {flightOpen_=false;flightView_=0;dragConsumed_=true;forceStateRefresh_=true;}
      flightAutoOpened_=true;
    }
    if (flightConfigured_ && followed.target.autoSwitch && !flightAutoOpened_ &&
        (followed.phase==flight::Phase::Live || followed.phase==flight::Phase::Stale) &&
        flight::positionAge(followed,now)!=UINT32_MAX &&
        ((followed.position.hasGround && !followed.position.onGround) ||
         (!followed.position.hasGround && followed.position.hasSpeed && followed.position.speedKt>=50)) &&
        WiFi.status()==WL_CONNECTED &&
        !setupOpen_ && !weatherOpen_ && !briefingOpen_ && !detailOpen_ && !touchWasDown_) {
      flightOpen_=flightAutoOpened_=true;
      forceStateRefresh_=true;
    }
  }
  if (wifi_ && wifi_->takeCloseRequest() && setupOpen_) {
    setupOpen_ = false;
    dragConsumed_ = true;
  }
  handleTouch(now);
  if (now - lastTouchDiagMs >= 5000) {
    lastTouchDiagMs = now;
    lastTouchStatusReadOk = false;
    uint8_t status = 0;
    const bool ok = touchStarted && gt911Read(touchAddr, kGt911StatusReg, &status, 1);
    if (ok) {
      lastTouchStatus = status;
      lastTouchStatusReadOk = true;
    }
    Serial.printf("Touch diag: started=%d addr=0x%02X SDA=%d SCL=%d INT=%d statusOk=%d status=0x%02X\n", touchStarted ? 1 : 0,
                  touchAddr, touchSda, touchScl, digitalRead(kTouchInt), ok ? 1 : 0, status);
  }
  if (now - lastSmokeFrameMs >= kRenderFrameMs && microRadarSmokeFrameReady()) {
    lastSmokeFrameMs = now;
    static MicroRadarDisplayState state;
    MapRasterReadGuard rasterGuard(maps_);
    const uint32_t mapRevision = maps_ ? maps_->visualRevision() : 0;
    const bool updateState = forceStateRefresh_ || lastStateMs == 0 || now - lastStateMs >= kAircraftStateMs ||
                             mapRevision != lastStateMapRevision ||
                             state.detailOpen != detailOpen_ || state.setupOpen != setupOpen_ || state.weatherOpen != weatherOpen_ || state.briefingOpen != briefingOpen_;
    if (radar_ && updateState) {
      const uint32_t preparationStartUs = micros();
      lastStateMs = now;
      lastStateMapRevision = mapRevision;
      forceStateRefresh_ = false;
      radar_->animate(now, MICRO_RADAR_MAX_DISPLAY_AIRCRAFT);
      memset(&state, 0, sizeof(state));
      const AppConfig cfg = radar_->snapshotConfig();
      state.rangeNm = cfg.rangeNm;
      static String lastWeatherZone;
      static bool weatherZoneInitialized = false;
      static bool weatherZoneValid = false;
      if (!weatherZoneInitialized || lastWeatherZone != cfg.timeZone) {
        lastWeatherZone = cfg.timeZone;
        weatherZoneInitialized = true;
        weatherZoneValid = weather::configureLocalZone(cfg.timeZone.c_str());
        Serial.printf("Weather time zone: %s (%s)\n",cfg.timeZone.c_str(),weatherZoneValid ? "local" : "unknown; UTC fallback");
      }
      state.weatherLocalTime = weatherZoneValid;
      copyText(state.weatherTimeZone, sizeof(state.weatherTimeZone), cfg.timeZone);
      if (weather_) weather_->snapshot(cfg.homeLat, cfg.homeLon, &state.weather);
      if (briefingOpen_ && briefing_ && briefingSnapshot_ &&
          (!lastBriefingSnapshotMs_ || now-lastBriefingSnapshotMs_>=1000 ||
           fabs(cfg.homeLat-lastBriefingLat_)>.000001 || fabs(cfg.homeLon-lastBriefingLon_)>.000001)) {
        briefing_->snapshot(cfg.homeLat,cfg.homeLon,briefingSnapshot_);
        lastBriefingSnapshotMs_=now;
        lastBriefingLat_=cfg.homeLat;lastBriefingLon_=cfg.homeLon;
      }
      state.briefing=briefing_ && briefing_->ready()?briefingSnapshot_:nullptr;
      state.mapEnabled = cfg.mapEnabled;
      state.airportsEnabled = cfg.airportsEnabled;
      state.airportLabelsEnabled = cfg.airportLabelsEnabled;
      state.rangeRingsEnabled = cfg.rangeRingsEnabled;
      state.outerRangeRingEnabled = false;
      state.scopeEdgeEnabled = cfg.scopeEdgeEnabled;
      state.cardinalLabelsEnabled = cfg.cardinalLabelsEnabled;
      state.ordinalLabelsEnabled = cfg.ordinalLabelsEnabled;
      state.rangeRingLabelsEnabled = cfg.rangeRingLabelsEnabled;
      state.metricUnits = cfg.units == Units::Metric;
      state.lightTheme = cfg.theme == ThemeMode::Light;
      state.trailsEnabled = cfg.trailsEnabled;
      state.sweepLineEnabled = cfg.sweepLineEnabled;
      state.labelDensity = 10;
      state.uiScale = cfg.uiScale;
      state.aircraftIconScale = cfg.aircraftIconScale;
      state.aircraftTextScale = cfg.aircraftTextScale;
      state.aircraftLabelSpacing = cfg.aircraftLabelSpacing;
      state.fontStyle = cfg.fontStyle;
      state.displayRotation = cfg.displayRotation;
      state.labelBackplateOpacity = cfg.labelBackplateOpacity;
      state.brightness = cfg.brightness;
      state.sweepSecondsPerRotation = cfg.sweepSecondsPerRotation;
      state.airportIconType = cfg.airportIconType;
      state.airportLabelScale = cfg.airportLabelScale;
      state.rangeRingStyle = cfg.rangeRingStyle;
      state.rangeRingThickness = cfg.rangeRingThickness;
      state.scopeEdgeThickness = cfg.scopeEdgeThickness;
      state.crosshairEnabled = cfg.crosshairEnabled;
      state.crosshairStyle = cfg.crosshairStyle;
      state.crosshairThickness = cfg.crosshairThickness;
      state.sweepFadeWidthDeg = cfg.sweepFadeWidthDeg;
      state.aircraftColor = cfg.aircraftColor;
      state.sweepColor = cfg.sweepColor;
      state.trailColor = cfg.trailColor;
      state.labelColor = cfg.labelColor;
      state.detailLabelColor = cfg.detailLabelColor;
      state.detailBackgroundColor = cfg.detailBackgroundColor;
      state.altitudeLabelColor = cfg.altitudeLabelColor;
      state.speedLabelColor = cfg.speedLabelColor;
      state.landColor = cfg.landColor;
      state.waterColor = cfg.waterColor;
      state.roadColor = cfg.roadColor;
      state.airportColor = cfg.airportColor;
      state.airportLabelColor = cfg.airportLabelColor;
      state.scopeBackgroundColor = cfg.scopeBackgroundColor;
      state.scopeOutsideColor = cfg.scopeOutsideColor;
      state.mapCoastColor = cfg.mapCoastColor;
      state.mapBorderColor = cfg.mapBorderColor;
      state.mapWaterLineColor = cfg.mapWaterLineColor;
      state.rangeRingColor = cfg.rangeRingColor;
      state.crosshairColor = cfg.crosshairColor;
      state.cardinalLabelColor = cfg.cardinalLabelColor;
      state.ordinalLabelColor = cfg.ordinalLabelColor;
      state.highlightColor = cfg.highlightColor;
      copyText(state.highlightCallsign, sizeof(state.highlightCallsign), cfg.highlightCallsign);
      state.mapStyle = static_cast<uint8_t>(cfg.mapStyle);
      state.aircraftLabelMode = static_cast<uint8_t>(cfg.aircraftLabelMode);
      rasterLat=cfg.homeLat;
      rasterLon=cfg.homeLon;
      rasterStyle=cfg.mapStyle;
      state.mapBrightness = cfg.mapBrightness;
      if (maps_ && cfg.mapEnabled) {
        const bool mapScopeChanged = mapRevision != cachedMapRevision || fabs(cfg.homeLat - cachedMapLat) > 0.000001 || fabs(cfg.homeLon - cachedMapLon) > 0.000001 ||
                                     cfg.rangeNm != cachedMapRange || cfg.mapEnabled != cachedMapEnabled ||
                                     cfg.airportsEnabled != cachedAirportsEnabled;
        if (mapScopeChanged || now - lastMapProjectMs > 1000) {
          lastMapProjectMs = now;
          cachedMapRevision = mapRevision;
          cachedMapLat = cfg.homeLat;
          cachedMapLon = cfg.homeLon;
          cachedMapRange = cfg.rangeNm;
          cachedMapEnabled = cfg.mapEnabled;
          cachedAirportsEnabled = cfg.airportsEnabled;
          const auto segments = maps_->projectSegments({cfg.homeLat, cfg.homeLon}, cfg.rangeNm, MICRO_RADAR_MAX_DISPLAY_MAP_SEGMENTS);
          cachedMapSegmentCount = segments.size() > MICRO_RADAR_MAX_DISPLAY_MAP_SEGMENTS ? MICRO_RADAR_MAX_DISPLAY_MAP_SEGMENTS : segments.size();
          for (uint16_t i = 0; i < cachedMapSegmentCount; ++i) {
            cachedMapSegments[i].x0 = segments[i].x0;
            cachedMapSegments[i].y0 = segments[i].y0;
            cachedMapSegments[i].x1 = segments[i].x1;
            cachedMapSegments[i].y1 = segments[i].y1;
            cachedMapSegments[i].kind = segments[i].kind;
          }
          cachedMapPointCount = 0;
          if (cfg.airportsEnabled) {
          const auto points = maps_->projectPoints({cfg.homeLat, cfg.homeLon}, cfg.rangeNm, MICRO_RADAR_MAX_DISPLAY_MAP_POINTS);
            cachedMapPointCount = points.size() > MICRO_RADAR_MAX_DISPLAY_MAP_POINTS ? MICRO_RADAR_MAX_DISPLAY_MAP_POINTS : points.size();
            for (uint8_t i = 0; i < cachedMapPointCount; ++i) {
              cachedMapPoints[i].x = points[i].x;
              cachedMapPoints[i].y = points[i].y;
              cachedMapPoints[i].kind = points[i].kind;
              strncpy(cachedMapPoints[i].label, points[i].code.c_str(), sizeof(cachedMapPoints[i].label) - 1);
              cachedMapPoints[i].label[sizeof(cachedMapPoints[i].label) - 1] = '\0';
            }
          }
        }
        state.mapSegmentCount = cachedMapSegmentCount;
        for (uint16_t i = 0; i < state.mapSegmentCount; ++i) state.mapSegments[i] = cachedMapSegments[i];
        if (cfg.airportsEnabled) {
          state.mapPointCount = cachedMapPointCount;
          for (uint8_t i = 0; i < state.mapPointCount; ++i) state.mapPoints[i] = cachedMapPoints[i];
        }
      }
      radar_->snapshotVisibleAircraft(&aircraftSnapshot, MICRO_RADAR_MAX_DISPLAY_AIRCRAFT);
        state.aircraftReceived = radar_->visibleAircraftCount();
        state.aircraftRendered = aircraftSnapshot.size() > MICRO_RADAR_MAX_DISPLAY_AIRCRAFT ? MICRO_RADAR_MAX_DISPLAY_AIRCRAFT : aircraftSnapshot.size();
        bool selectedFound = false;
        for (uint16_t i = 0; i < state.aircraftRendered; ++i) {
          state.aircraft[i].x = static_cast<int16_t>(aircraftSnapshot[i].renderX);
          state.aircraft[i].y = static_cast<int16_t>(aircraftSnapshot[i].renderY);
          state.aircraft[i].altitudeFt = aircraftSnapshot[i].baroAltitudeFt.available()
                                             ? aircraftSnapshot[i].baroAltitudeFt.value
                                             : aircraftSnapshot[i].geomAltitudeFt.available() ? aircraftSnapshot[i].geomAltitudeFt.value : 0;
          state.aircraft[i].speedKt = aircraftSnapshot[i].groundSpeedKt.available() ? static_cast<uint16_t>(aircraftSnapshot[i].groundSpeedKt.value) : 0;
          state.aircraft[i].trailCount = aircraftSnapshot[i].trailCount;
          for (uint8_t j = 0; j < state.aircraft[i].trailCount && j < 8; ++j) {
            state.aircraft[i].trailX[j] = aircraftSnapshot[i].trailX[j];
            state.aircraft[i].trailY[j] = aircraftSnapshot[i].trailY[j];
          }
          if (aircraftSnapshot[i].callsign.available() && !aircraftSnapshot[i].callsign.value.isEmpty()) {
            copyLabel(state.aircraft[i].label, aircraftSnapshot[i].callsign.value);
          } else {
            copyLabel(state.aircraft[i].label, aircraftSnapshot[i].icao24);
          }
          copyText(state.aircraft[i].icao, sizeof(state.aircraft[i].icao), aircraftSnapshot[i].icao24);
          copyText(state.aircraft[i].registration, sizeof(state.aircraft[i].registration),
                   aircraftSnapshot[i].registration.available() ? aircraftSnapshot[i].registration.value : "");
          copyText(state.aircraft[i].typeCode, sizeof(state.aircraft[i].typeCode),
                   aircraftSnapshot[i].typeCode.available() ? aircraftSnapshot[i].typeCode.value : "");
          copyText(state.aircraft[i].airline, sizeof(state.aircraft[i].airline),
                   aircraftSnapshot[i].airlineName.available() ? aircraftSnapshot[i].airlineName.value : "");
          const char* rawOperatorName = aircraftSnapshot[i].operatorName.available() ? aircraftSnapshot[i].operatorName.value.c_str() : "";
          const char* operatorName = operator_names::restore(aircraftSnapshot[i].icao24.c_str(), rawOperatorName);
          if (aircraftSnapshot[i].selected && operatorName != rawOperatorName) {
            static const char* lastRestoredName = nullptr;
            static char lastRestoredIcao[7] {};
            if (lastRestoredName != operatorName || strcmp(lastRestoredIcao, aircraftSnapshot[i].icao24.c_str())) {
              copyText(lastRestoredIcao, sizeof(lastRestoredIcao), aircraftSnapshot[i].icao24);
              lastRestoredName = operatorName;
              Serial.printf("Operator accents restored: %s %s\n", lastRestoredIcao, operatorName);
            }
          }
          copyText(state.aircraft[i].operatorName, sizeof(state.aircraft[i].operatorName), operatorName);
          copyText(state.aircraft[i].modelName, sizeof(state.aircraft[i].modelName),
                   aircraftSnapshot[i].modelName.available() ? aircraftSnapshot[i].modelName.value : "");
          copyText(state.aircraft[i].routeOrigin, sizeof(state.aircraft[i].routeOrigin),
                   aircraftSnapshot[i].routeOrigin.available() ? aircraftSnapshot[i].routeOrigin.value : "");
          copyText(state.aircraft[i].routeDestination, sizeof(state.aircraft[i].routeDestination),
                   aircraftSnapshot[i].routeDestination.available() ? aircraftSnapshot[i].routeDestination.value : "");
          char routeKey[17] {};
          state.aircraft[i].routeCallsignValid=aircraftSnapshot[i].callsign.available() &&
            routeLookupKey(aircraftSnapshot[i].callsign.value.c_str(),routeKey,sizeof(routeKey));
          state.aircraft[i].routeLookupState=aircraftSnapshot[i].routeLookupState;
          state.aircraft[i].routeLookupChangedMs=aircraftSnapshot[i].routeLookupChangedMs;
          copyText(state.aircraft[i].squawk, sizeof(state.aircraft[i].squawk),
                   aircraftSnapshot[i].squawk.available() ? aircraftSnapshot[i].squawk.value : "");
          copyText(state.aircraft[i].emergency, sizeof(state.aircraft[i].emergency),
                   aircraftSnapshot[i].emergency.available() ? aircraftSnapshot[i].emergency.value : "");
          state.aircraft[i].iconType = cachedAircraftIcon(aircraftSnapshot[i], i);
          if (aircraftSnapshot[i].headingDeg.available()) {
            state.aircraft[i].headingDeg = static_cast<int16_t>(aircraftSnapshot[i].headingDeg.value);
          } else if (aircraftSnapshot[i].trackDeg.available()) {
            state.aircraft[i].headingDeg = static_cast<int16_t>(aircraftSnapshot[i].trackDeg.value);
          }
          state.aircraft[i].stale = aircraftSnapshot[i].stale;
          state.aircraft[i].selected = aircraftSnapshot[i].selected;
          if (aircraftSnapshot[i].selected) {
            copyText(state.selectedDetails.icao, sizeof(state.selectedDetails.icao), aircraftSnapshot[i].icao24);
            copyText(state.selectedDetails.airline, sizeof(state.selectedDetails.airline),
                     aircraftSnapshot[i].airlineName.available() ? aircraftSnapshot[i].airlineName.value : "");
            copyText(state.selectedDetails.operatorName, sizeof(state.selectedDetails.operatorName), operatorName);
            copyText(state.selectedDetails.modelName, sizeof(state.selectedDetails.modelName),
                     aircraftSnapshot[i].modelName.available() ? aircraftSnapshot[i].modelName.value : "");
          }
          state.aircraft[i].tracked = aircraftSnapshot[i].tracked;
          state.aircraft[i].emergencyActive = isEmergencyAircraft(aircraftSnapshot[i]);
          if (detailOpen_ && aircraftSnapshot[i].selected) selectedFound = true;
        }
      for (uint16_t i = state.aircraftRendered; i < MICRO_RADAR_MAX_DISPLAY_AIRCRAFT; ++i) {
        memset(&state.aircraft[i], 0, sizeof(state.aircraft[i]));
      }
      if (detailOpen_ && !selectedFound) detailOpen_ = false;
      state.detailOpen = detailOpen_;
      state.preparationUs = micros() - preparationStartUs;
    }
    if (maps_) {
      const MapRasterView raster=maps_->rasterForLocation(rasterLat,rasterLon,rasterStyle);
      state.rasterBackgroundReady=raster.pixels!=nullptr;
      state.rasterBackground=raster.pixels;
      state.rasterBackgroundHash=raster.hash;
      state.rasterRangeNm=raster.rangeNm;
      state.mapLoading=state.mapEnabled && !maps_->isCurrentForLocation(rasterLat,rasterLon,state.rangeNm,rasterStyle);
      static uint32_t lastPresentedMapRevision = 0;
      if (mapRevision != lastPresentedMapRevision) {
        lastPresentedMapRevision = mapRevision;
        Serial.printf("Map presented: revision=%lu range=%u raster=%u airports=%u\n",static_cast<unsigned long>(mapRevision),state.rangeNm,state.rasterRangeNm,state.mapPointCount);
      }
    }
    state.pinchActive=pinch_.preview();
    state.pinchRangeNm=pinch_.rangeNm();
    if (weatherView_) {
      weatherScrollMaximum_ = weather::reportMaxScroll(weatherView_ == 1 ? state.weather.rawMetar : state.weather.rawTaf);
      if (weatherScrollOffset_ > weatherScrollMaximum_) weatherScrollOffset_ = weatherScrollMaximum_;
    } else if (weatherOpen_) {
      const uint8_t pages = weather::forecastPages(state.weather, weather::currentEpoch(state.weather, now));
      if (weatherPage_ >= pages) weatherPage_ = pages - 1;
    }
    if (briefingOpen_ && state.briefing) {
      const auto& product=briefingType_?state.briefing->sigmets:state.briefing->pireps;
      const uint32_t epoch=briefing::currentEpoch(*state.briefing,now);
      if (briefingRaw_) {
        bool found=false;
        for(unsigned i=0;i<product.count;++i) if(!strcmp(product.reports[i].id,briefingSelectedId_)) {
          briefingSelected_=i; found=true; break;
        }
        if(!found){briefingRaw_=false;briefingPage_=0;}
      }
      const unsigned pages=briefingRaw_?weather::reportPages(product.reports[briefingSelected_].raw):briefing::pages(briefing::visible(product,briefingType_!=0,epoch));
      if(briefingPage_>=pages)briefingPage_=pages-1;
    }
    state.briefingOpen=briefingOpen_;
    state.briefingRaw=briefingRaw_;
    state.briefingType=briefingType_;
    state.briefingPage=briefingPage_;
    state.briefingSelected=briefingSelected_;
    state.weatherOpen = weatherOpen_;
    state.flightOpen = flightOpen_;
    state.flightView = flightView_;
    state.flightZoomPermille = flightZoomPermille(flightOpen_ && !flightView_ && pinch_.preview() ? pinch_.rangeNm() : flightZoomRange_);
    state.followedFlight = followed;
    state.weatherView = weatherView_;
    state.weatherPage = weatherPage_;
    state.weatherScrollOffset = weatherScrollOffset_;
    state.setupOpen = setupOpen_;
    state.initialSetup = wifi_ && wifi_->initialSetup();
    if (updateState) state.setupPhoneConnected = setupOpen_ && state.initialSetup && wifi_->phoneConnected();
    state.setupActive = wifi_ && wifi_->active();
    state.setupSecondsRemaining = wifi_ ? wifi_->secondsRemaining(now) : 0;
    state.setupApReady = wifi_ && wifi_->apReady();
    state.savedWifiAvailable = wifi_ && wifi_->hasSavedNetwork();
    state.wifiConnecting = wifi_ && wifi_->connecting();
    if (wifi_) copyText(state.wifiSsid, sizeof(state.wifiSsid), wifi_->ssid());
    copyText(state.stationIp, sizeof(state.stationIp), WiFi.localIP().toString());
    copyText(state.setupIp, sizeof(state.setupIp), WiFi.softAPIP().toString());
    state.wifiConnected = wifi_ && wifi_->connected();
    state.providerOk = state.aircraftReceived > 0;
    microRadarSmokeSetState(state);
    microRadarSmokeTick();
  }
  lastFrameMs_ = millis();
}

void RadarUi::invalidate() {
  (void)radar_;
}

void RadarUi::openSetup() {
  setupOpen_ = true;
  weatherReportDragging_ = false;
  pinch_.cancel();
  detailOpen_ = false;
  selectedIcao_ = "";
  if (radar_) radar_->clearSelection();
  // An automatic recovery must not turn a touch already in progress into a tap.
  dragConsumed_ = true;
}

void RadarUi::handleTouch(uint32_t now) {
  if (!radar_ || now - lastTouchPollMs_ < kTouchPollMs) return;
  lastTouchPollMs_ = now;
  TouchFrame frame;
  const int sample=readTouchFrame(&frame);
  if (sample==-2) {
    pinch_.cancel();
    weatherReportDragging_ = false;
    dragConsumed_=touchMoved_=true;
    return;
  }
  if (sample>=0) {
    const bool wasCaptured=pinch_.captured();
    const bool globe=flightOpen_ && !flightIdle_ && !flightView_ && !setupOpen_;
    const PinchUpdate zoom=pinch_.update(frame,globe ? flightZoomRange_ : radar_->rangeNm(),!setupOpen_ && !detailOpen_ && !weatherOpen_ && !briefingOpen_ && (!flightOpen_ || globe));
    if (!wasCaptured && pinch_.captured()) Serial.printf("Pinch begin: contacts=%u range=%u\n",frame.count,radar_->rangeNm());
    if (zoom.consumed) {
      weatherReportDragging_ = false;
      dragConsumed_=touchMoved_=true;
      touchStartedOnRangeLabel_=false;
      touchWasDown_=frame.count>0;
      if (zoom.commit) {
        if (globe) flightZoomRange_=flightZoomRange(zoom.rangeNm);
        else {
          radar_->setRange(zoom.rangeNm);
          persistRadarConfig();
        }
        forceStateRefresh_=true;
      } else if (wasCaptured && !pinch_.captured()) {
        Serial.println("Pinch end: unchanged or cancelled");
      }
      return;
    }
  } else if (pinch_.captured()) {
    return; // A missing GT911 sample is never a release.
  }
  const bool down=sample<0 ? touchWasDown_ : sample>0;
  TouchPoint primary {lastTouchX_,lastTouchY_};
  if (sample>0) {
    primary=unrotateTouchPoint(mapTouchPoint(frame.contacts[0].point.x,frame.contacts[0].point.y),radar_->snapshotConfig().displayRotation);
  }
  if (down && !touchWasDown_) {
    touchDownMs_ = now;
    touchStartX_ = lastTouchX_ = primary.x;
    touchStartY_ = lastTouchY_ = primary.y;
    touchStartedOnRangeLabel_ = inRangeLabel(primary.x, primary.y);
    dragConsumed_ = false;
    touchMoved_ = false;
    weatherScrollStart_ = weatherScrollOffset_;
    weatherReportDragging_ = false;
  } else if (down) {
    lastTouchX_ = primary.x;
    lastTouchY_ = primary.y;
    if (isTouchDrag(touchStartX_, touchStartY_, primary.x, primary.y)) touchMoved_ = true;
    if (weatherOpen_ && weatherView_ && !setupOpen_ &&
        (weatherReportDragging_ || (!dragConsumed_ && isReportScroll(touchStartX_, touchStartY_, primary.x, primary.y)))) {
      weatherReportDragging_ = dragConsumed_ = true;
      weatherScrollOffset_ = reportScrollOffset(weatherScrollStart_, touchStartY_, primary.y, weatherScrollMaximum_);
    } else if (!setupOpen_ && !dragConsumed_ && isSetupSwipe(touchStartX_, touchStartY_, primary.x, primary.y)) {
      openSetup();
      lastTouchActionMs_ = now;
    } else if (!setupOpen_ && !detailOpen_ && !dragConsumed_) {
      const int page=flightOpen_?3:briefingOpen_?2:weatherOpen_?1:0;
      const int next=swipedPage(page,touchStartX_,touchStartY_,primary.x,primary.y,true);
      if(next>=0) {
        weatherOpen_=next==1;briefingOpen_=next==2;
        flightOpen_=next==3;
        if(page==3 || next==3)flightAutoOpened_=true;
        weatherView_=weatherPage_=briefingType_=briefingPage_=0;
        briefingRaw_=false;lastBriefingSnapshotMs_=0;
        forceStateRefresh_=dragConsumed_=true;
        lastTouchActionMs_=now;
        Serial.printf("Screen page: %s\n",next==3?"globe":next==2?"local briefing":next==1?"weather":"radar");
      } else if(weatherOpen_ || briefingOpen_) {
        const int direction=reportSwipe(touchStartX_,touchStartY_,primary.x,primary.y);
        if(direction) {
          auto& current=briefingOpen_?briefingPage_:weatherPage_;
          if(direction>0)++current;
          else if(current)--current;
          forceStateRefresh_=dragConsumed_=true;
        }
      }
    }
  }

  if (!down && touchWasDown_) {
    const uint32_t heldMs = now - touchDownMs_;
    if (heldMs < kMaxTapDurationMs && !dragConsumed_ && !touchMoved_) {
      if (setupOpen_) {
        const SetupAction action = setupActionAt(touchStartX_, touchStartY_);
        if (action == setupActionAt(lastTouchX_, lastTouchY_)) {
          const bool initial = wifi_ && wifi_->initialSetup();
          const bool qr = initial && (wifi_->apReady() || wifi_->connected());
          if (action == SetupAction::Back && !initial) setupOpen_ = false;
          if (wifi_ && action == (qr ? SetupAction::Back : SetupAction::StartWifi)) {
            if (wifi_->active() && !wifi_->connected()) wifi_->stopSetup();
            else wifi_->startSetup();
          }
          if (action == SetupAction::RetryWifi && wifi_ && wifi_->hasSavedNetwork() &&
              (!initial || (!wifi_->active() && !qr) || (!wifi_->connected() && wifi_->phoneConnected() && !wifi_->connecting())))
            wifi_->retrySavedNetwork();
        }
        lastTouchActionMs_ = now;
      } else if (flightOpen_) {
        const int zoom=flightZoomActionAt(touchStartX_,touchStartY_);
        if (!flightIdle_ && !flightView_ && zoom && zoom==flightZoomActionAt(lastTouchX_,lastTouchY_)) {
          flightZoomRange_=stepFlightZoom(flightZoomRange_,zoom);
        } else if (touchInDetailDismiss(touchStartX_,touchStartY_) && touchInDetailDismiss(lastTouchX_,lastTouchY_)) {
          flightOpen_=false;
          flightAutoOpened_=true;
        } else if(!flightIdle_) flightView_=(flightView_+1)%3;
        forceStateRefresh_=true;
        lastTouchActionMs_=now;
      } else if (briefingOpen_) {
        const auto action=briefingActionAt(touchStartX_,touchStartY_,briefingRaw_);
        if(action==briefingActionAt(lastTouchX_,lastTouchY_,briefingRaw_)) {
          if(action==BriefingAction::Pireps||action==BriefingAction::Sigmets) {
            briefingType_=action==BriefingAction::Sigmets?1:0;briefingRaw_=false;briefingPage_=0;
          }
          if(action==BriefingAction::Back){briefingRaw_=false;briefingPage_=0;}
          if(action==BriefingAction::Previous&&briefingPage_)--briefingPage_;
          if(action==BriefingAction::Next)++briefingPage_;
          if((action==BriefingAction::FirstCard||action==BriefingAction::SecondCard)&&briefingSnapshot_) {
            const auto& product=briefingType_?briefingSnapshot_->sigmets:briefingSnapshot_->pireps;
            uint8_t indexes[kBriefingReportLimit] {};
            const unsigned count=briefing::visible(product,briefingType_!=0,briefing::currentEpoch(*briefingSnapshot_,now),indexes);
            const unsigned item=briefingPage_*2+(action==BriefingAction::SecondCard?1:0);
            if(item<count) {
              briefingSelected_=indexes[item];
              snprintf(briefingSelectedId_,sizeof(briefingSelectedId_),"%s",product.reports[briefingSelected_].id);
              briefingRaw_=true;briefingPage_=0;
            }
          }
          forceStateRefresh_=true;
        }
        lastTouchActionMs_=now;
      } else if (weatherOpen_) {
        const WeatherAction action = weatherActionAt(touchStartX_, touchStartY_, weatherView_ != 0);
        if (action == weatherActionAt(lastTouchX_, lastTouchY_, weatherView_ != 0)) {
          if (action == WeatherAction::Metar) { weatherView_ = 1; weatherPage_ = 0; weatherScrollOffset_ = 0; }
          if (action == WeatherAction::Taf) { weatherView_ = 2; weatherPage_ = 0; weatherScrollOffset_ = 0; }
          if (action == WeatherAction::Back) { weatherView_ = weatherPage_ = 0; weatherScrollOffset_ = 0; }
        }
        lastTouchActionMs_ = now;
      } else if (detailOpen_) {
        if (touchInDetailDismiss(touchStartX_, touchStartY_) || touchInDetailDismiss(lastTouchX_, lastTouchY_)) {
          detailOpen_ = false;
          selectedIcao_ = "";
          radar_->clearSelection();
          lastTouchActionMs_ = now;
        }
      } else if (!touchStartedOnRangeLabel_ && !inRangeLabel(lastTouchX_, lastTouchY_) &&
                 inCircle(touchStartX_, touchStartY_) && now - lastTouchActionMs_ > kTapDebounceMs) {
        // Defer selection until release so an aircraft cannot intercept a swipe.
        openAircraftDetailAt(touchStartX_, touchStartY_, now);
      }
    }
    touchStartedOnRangeLabel_ = false;
    weatherReportDragging_ = false;
  }
  touchWasDown_ = down;
}

bool RadarUi::touchInDetailDismiss(uint16_t x, uint16_t y) const {
  return x >= 132 && x <= 348 && y >= 398 && y <= 456;
}

bool RadarUi::openAircraftDetailAt(uint16_t x, uint16_t y, uint32_t now) {
  const bool selected = radar_->selectNearestDisplayPoint(static_cast<int16_t>(x) - kScreenCenter, static_cast<int16_t>(y) - kScreenCenter, MICRO_RADAR_MAX_DISPLAY_AIRCRAFT);
  if (!selected) {
    Serial.printf("Aircraft tap miss: screen=%u,%u radar=%d,%d\n", x, y, static_cast<int>(x) - kScreenCenter, static_cast<int>(y) - kScreenCenter);
    return false;
  }
  Aircraft selectedAircraft;
  selectedIcao_ = "";
  if (radar_->snapshotSelectedAircraft(&selectedAircraft)) selectedIcao_=selectedAircraft.icao24;
  detailOpen_ = true;
  lastTouchActionMs_ = now;
  Serial.printf("Aircraft detail open: %s at screen=%u,%u\n", selectedIcao_.c_str(), x, y);
  return true;
}

void RadarUi::persistRadarConfig() {
  if (!config_ || !radar_) return;
  AppConfig cfg = config_->get();
  AppConfig runtime = radar_->snapshotConfig();
  cfg.rangeNm = runtime.rangeNm;
  cfg.mapEnabled = runtime.mapEnabled;
  config_->saveAtomic(cfg);
}

}  // namespace micro_radar
