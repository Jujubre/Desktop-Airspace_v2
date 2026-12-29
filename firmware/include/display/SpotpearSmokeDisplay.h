#pragma once

#include <stdint.h>
#include "aircraft/RouteLookup.h"
#include "weather/WeatherData.h"
#include "flight/FlightTrack.h"
#include "briefing/BriefingData.h"

constexpr uint16_t MICRO_RADAR_MAX_DISPLAY_AIRCRAFT = 48;
constexpr uint16_t MICRO_RADAR_MAX_DISPLAY_MAP_SEGMENTS = 900;
constexpr uint8_t MICRO_RADAR_MAX_DISPLAY_MAP_POINTS = 24;

struct MicroRadarDisplayAircraft {
  int16_t x;
  int16_t y;
  int16_t headingDeg;
  int32_t altitudeFt;
  uint16_t speedKt;
  char label[9];
  char icao[7];
  char registration[11];
  char typeCode[8];
  char airline[22];
  char operatorName[22];
  char modelName[24];
  char routeOrigin[8];
  char routeDestination[8];
  bool routeCallsignValid;
  micro_radar::RouteLookupState routeLookupState;
  uint32_t routeLookupChangedMs;
  char squawk[6];
  char emergency[16];
  int16_t trailX[8];
  int16_t trailY[8];
  uint8_t trailCount;
  uint8_t iconType;
  bool stale;
  bool selected;
  bool tracked;
  bool emergencyActive;
};

// Full text is needed only for the selected aircraft. Keeping these buffers
// out of all 48 radar rows preserves internal RAM for TLS and map downloads.
struct MicroRadarDisplayDetails {
  char icao[7];
  char airline[128];
  char operatorName[128];
  char modelName[128];
};
static_assert(sizeof(MicroRadarDisplayAircraft) <= 256, "Radar rows must stay compact for network headroom");

struct MicroRadarDisplaySegment {
  int16_t x0;
  int16_t y0;
  int16_t x1;
  int16_t y1;
  uint8_t kind;
};

struct MicroRadarDisplayMapPoint {
  int16_t x;
  int16_t y;
  uint8_t kind;
  char label[6];
};

struct MicroRadarDisplayState {
  uint32_t preparationUs;
  uint16_t rangeNm;
  bool pinchActive;
  uint16_t pinchRangeNm;
  uint16_t aircraftReceived;
  uint16_t aircraftRendered;
  uint8_t labelDensity;
  uint8_t mapStyle;
  uint8_t aircraftLabelMode;
  uint8_t uiScale;
  uint8_t aircraftIconScale;
  uint8_t aircraftTextScale;
  uint8_t aircraftLabelSpacing;
  uint8_t fontStyle;
  uint8_t displayRotation;
  uint8_t labelBackplateOpacity;
  uint8_t brightness;
  uint8_t sweepSecondsPerRotation;
  uint8_t airportIconType;
  uint8_t airportLabelScale;
  uint8_t rangeRingStyle;
  uint8_t rangeRingThickness;
  uint8_t scopeEdgeThickness;
  uint8_t crosshairStyle;
  uint8_t crosshairThickness;
  uint8_t sweepFadeWidthDeg;
  uint32_t aircraftColor;
  uint32_t sweepColor;
  uint32_t trailColor;
  uint32_t labelColor;
  uint32_t detailLabelColor;
  uint32_t detailBackgroundColor;
  uint32_t altitudeLabelColor;
  uint32_t speedLabelColor;
  uint32_t landColor;
  uint32_t waterColor;
  uint32_t roadColor;
  uint32_t airportColor;
  uint32_t airportLabelColor;
  uint32_t scopeBackgroundColor;
  uint32_t scopeOutsideColor;
  uint32_t mapCoastColor;
  uint32_t mapBorderColor;
  uint32_t mapWaterLineColor;
  uint32_t rangeRingColor;
  uint32_t crosshairColor;
  uint32_t cardinalLabelColor;
  uint32_t ordinalLabelColor;
  uint32_t highlightColor;
  char highlightCallsign[11];
  bool mapEnabled;
  bool airportsEnabled;
  bool airportLabelsEnabled;
  bool rangeRingsEnabled;
  bool outerRangeRingEnabled;
  bool scopeEdgeEnabled;
  bool cardinalLabelsEnabled;
  bool ordinalLabelsEnabled;
  bool rangeRingLabelsEnabled;
  bool crosshairEnabled;
  bool wifiConnected;
  bool providerOk;
  bool metricUnits;
  bool lightTheme;
  bool trailsEnabled;
  bool sweepLineEnabled;
  bool tracking;
  bool touchDetected;
  bool touchActive;
  bool mapLoading;
  bool rasterBackgroundReady;
  const uint16_t* rasterBackground;
  uint32_t rasterBackgroundHash;
  uint16_t rasterRangeNm;
  uint8_t mapBrightness;
  bool detailOpen;
  bool flightOpen;
  uint8_t flightView;
  uint16_t flightZoomPermille;
  micro_radar::flight::Snapshot followedFlight;
  char weatherTimeZone[64];
  bool weatherLocalTime;
  bool weatherOpen;
  uint8_t weatherView;
  uint8_t weatherPage;
  uint16_t weatherScrollOffset;
  micro_radar::WeatherSnapshot weather;
  const micro_radar::BriefingSnapshot* briefing;
  bool briefingOpen;
  bool briefingRaw;
  uint8_t briefingType;
  uint8_t briefingPage;
  uint8_t briefingSelected;
  bool setupOpen;
  bool initialSetup;
  bool setupPhoneConnected;
  bool setupActive;
  uint16_t setupSecondsRemaining;
  bool setupApReady;
  bool savedWifiAvailable;
  bool wifiConnecting;
  char wifiSsid[33];
  char stationIp[16];
  char setupIp[16];
  uint16_t mapSegmentCount;
  uint8_t mapPointCount;
  MicroRadarDisplayDetails selectedDetails;
  MicroRadarDisplayAircraft aircraft[MICRO_RADAR_MAX_DISPLAY_AIRCRAFT];
  MicroRadarDisplaySegment mapSegments[MICRO_RADAR_MAX_DISPLAY_MAP_SEGMENTS];
  MicroRadarDisplayMapPoint mapPoints[MICRO_RADAR_MAX_DISPLAY_MAP_POINTS];
};

bool microRadarSmokeBegin();
bool microRadarSmokeLoadAtlas();
const char* microRadarSmokeRendererRevision();
bool flightReliefLoaded();
bool microRadarSmokeAtlasReady();
uint32_t microRadarSmokeGlobePreviewMicros();
uint32_t microRadarSmokeIdleFrames();
uint32_t microRadarSmokeIdleMicros();
void microRadarSmokeTick();
bool microRadarSmokeFrameReady();
void microRadarSmokeSetState(const MicroRadarDisplayState& state);
