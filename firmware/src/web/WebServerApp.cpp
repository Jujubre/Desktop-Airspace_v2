#include "web/WebServerApp.h"
#include "web/ConfigSecrets.h"
#include "config/SetupProgress.h"
#include "flight/FlightConfig.h"
#include "flight/FlightAtlas.h"
#include "display/SpotpearSmokeDisplay.h"
#include <esp_heap_caps.h>

#include <ArduinoJson.h>
#include <LittleFS.h>
#include <mbedtls/sha256.h>
#include <Update.h>
#include <WiFi.h>
#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <atomic>

namespace micro_radar {

namespace {
String sessionToken;
String configImportBody;
struct AtlasUpload { uint8_t* bytes; size_t received,expected; bool failed; };
std::atomic<bool> atlasBusy{false};
std::atomic<uint8_t> atlasInstallState{0};
void installAtlasTask(void* argument) {
  auto* payload=static_cast<AtlasUpload*>(argument);
  auto* bytes=payload->bytes;
  const size_t length=payload->received;
  free(payload);
  flight::Atlas atlas;
  atlasInstallState=2;
  const bool relief=length==flight::kReliefBytes;
  auto cooperate=[](){vTaskDelay(1);};
  if(!(relief ? flight::validRelief(bytes,length,cooperate) : atlas.open(bytes,length,cooperate))) atlasInstallState=5;
  else {
    atlasInstallState=3;
    const char* temporary=relief?"/flight-relief.tmp":"/flight-atlas.tmp";
    File file=LittleFS.open(temporary,"w");
    bool ok=static_cast<bool>(file);
    for(size_t offset=0;ok && offset<length;offset+=4096) {
      const size_t count=min<size_t>(4096,length-offset);
      ok=file.write(bytes+offset,count)==count;vTaskDelay(1);
    }
    file.close();
    if(ok)ok=LittleFS.rename(temporary,relief?flight::kReliefPath:flight::kAtlasPath);
    if(!ok)LittleFS.remove(temporary);
    atlasInstallState=ok?4:6;
  }
  heap_caps_free(bytes);atlasBusy=false;vTaskDelete(nullptr);
}

String sha256Hex(const String& input) {
  uint8_t hash[32] = {};
  mbedtls_sha256(reinterpret_cast<const unsigned char*>(input.c_str()), input.length(), hash, 0);
  char out[65] = {};
  for (uint8_t i = 0; i < 32; ++i) snprintf(out + i * 2, 3, "%02x", hash[i]);
  return String(out);
}

String makeSessionToken() {
  String token;
  for (uint8_t i = 0; i < 4; ++i) token += String(esp_random(), HEX);
  return token;
}

bool hasSession(AsyncWebServerRequest* req) {
  if (sessionToken.isEmpty() || !req->hasHeader("Cookie")) return false;
  return req->getHeader("Cookie")->value().indexOf("desktop_airspace_session=" + sessionToken) >= 0;
}

bool requireAuth(AsyncWebServerRequest* req, ConfigManager* config) {
  (void)req;
  (void)config;
  return true;
}
bool requireLocalRemoteSetup(AsyncWebServerRequest* req) {
  const IPAddress address=req->client()->remoteIP();
  const bool privateIp=address[0]==10 || (address[0]==172&&address[1]>=16&&address[1]<=31) ||
    (address[0]==192&&address[1]==168) || (address[0]==169&&address[1]==254);
  const String host=req->host(),station=WiFi.localIP().toString(),accessPoint=WiFi.softAPIP().toString();
  const bool knownHost=host==station||host==station+":80"||host==accessPoint||host==accessPoint+":80";
  if(!privateIp||!knownHost||(req->hasHeader("Origin")&&req->getHeader("Origin")->value()!=String("http://")+host)) {
    req->send(403,"application/json","{\"ok\":false,\"error\":\"Pair from the device local Wi-Fi panel\"}");return false;
  }
  return true;
}

String colorToHex(uint32_t rgb) {
  char out[8] = {};
  snprintf(out, sizeof(out), "#%06lX", static_cast<unsigned long>(rgb & 0xFFFFFF));
  return String(out);
}

String normalizeCallsign(String value) {
  value.trim();
  value.toUpperCase();
  if (value.length() > 10) value.remove(10);
  return value;
}

uint32_t parseColor(String value, uint32_t fallback) {
  value.trim();
  if (value.startsWith("#")) value.remove(0, 1);
  if (value.length() != 6) return fallback;
  return static_cast<uint32_t>(strtoul(value.c_str(), nullptr, 16)) & 0xFFFFFF;
}

bool parseFiniteDouble(String value, double* out) {
  value.trim();
  if (value.isEmpty()) return false;
  char* end = nullptr;
  const double parsed = strtod(value.c_str(), &end);
  if (end == value.c_str() || !isfinite(parsed)) return false;
  while (*end != '\0') {
    if (!isspace(static_cast<unsigned char>(*end))) return false;
    ++end;
  }
  *out = parsed;
  return true;
}

uint32_t jsonColor(JsonVariantConst value, uint32_t fallback) {
  if (value.isNull()) return fallback;
  if (value.is<const char*>()) return parseColor(String(value.as<const char*>()), fallback);
  if (value.is<uint32_t>()) return value.as<uint32_t>() & 0xFFFFFF;
  if (value.is<int>()) return static_cast<uint32_t>(value.as<int>()) & 0xFFFFFF;
  return fallback;
}

void applyConfigImport(const JsonDocument& doc, AppConfig* cfg) {
  if (!cfg) return;
  cfg->schemaVersion = 14;
  readFlightConfig(doc,*cfg);
  if (!doc["wifiSsid"].isNull()) cfg->wifiSsid = doc["wifiSsid"].as<String>();
  if (!doc["wifiPassword"].isNull()) cfg->wifiPassword = doc["wifiPassword"].as<String>();
  if (!doc["homeLat"].isNull()) cfg->homeLat = doc["homeLat"].as<double>();
  if (!doc["homeLon"].isNull()) cfg->homeLon = doc["homeLon"].as<double>();
  if (!doc["locationName"].isNull()) cfg->locationName = doc["locationName"].as<String>();
  if (!doc["timeZone"].isNull()) cfg->timeZone = doc["timeZone"].as<String>();
  if (!doc["geoapifyApiKey"].isNull()) cfg->geoapifyApiKey = doc["geoapifyApiKey"].as<String>();
  if (!doc["mapBrightness"].isNull()) cfg->mapBrightness = doc["mapBrightness"].as<uint8_t>();
  if (!doc["rangeNm"].isNull()) {
    int requestedRange = doc["rangeNm"].as<int>();
    requestedRange = requestedRange < 5 ? 5 : requestedRange > 320 ? 320 : requestedRange;
    cfg->rangeNm = static_cast<uint16_t>(((requestedRange + 2) / 5) * 5);
  }
  cfg->mapEnabled = true;
  if (!doc["airportsEnabled"].isNull()) cfg->airportsEnabled = doc["airportsEnabled"].as<bool>();
  if (!doc["airportLabelsEnabled"].isNull()) cfg->airportLabelsEnabled = doc["airportLabelsEnabled"].as<bool>();
  if (!doc["rangeRingsEnabled"].isNull()) cfg->rangeRingsEnabled = doc["rangeRingsEnabled"].as<bool>();
  cfg->outerRangeRingEnabled = false;
  if (!doc["scopeEdgeEnabled"].isNull()) cfg->scopeEdgeEnabled = doc["scopeEdgeEnabled"].as<bool>();
  if (!doc["cardinalLabelsEnabled"].isNull()) cfg->cardinalLabelsEnabled = doc["cardinalLabelsEnabled"].as<bool>();
  if (!doc["ordinalLabelsEnabled"].isNull()) cfg->ordinalLabelsEnabled = doc["ordinalLabelsEnabled"].as<bool>();
  if (!doc["rangeRingLabelsEnabled"].isNull()) cfg->rangeRingLabelsEnabled = doc["rangeRingLabelsEnabled"].as<bool>();
  if (!doc["crosshairEnabled"].isNull()) cfg->crosshairEnabled = doc["crosshairEnabled"].as<bool>();
  if (!doc["trailsEnabled"].isNull()) cfg->trailsEnabled = doc["trailsEnabled"].as<bool>();
  if (!doc["sweepLineEnabled"].isNull()) cfg->sweepLineEnabled = doc["sweepLineEnabled"].as<bool>();
  if (!doc["showGroundAircraft"].isNull()) cfg->showGroundAircraft = doc["showGroundAircraft"].as<bool>();
  cfg->labelDensity = 10;
  if (!doc["uiScale"].isNull()) cfg->uiScale = doc["uiScale"].as<uint8_t>();
  if (!doc["aircraftIconScale"].isNull()) cfg->aircraftIconScale = doc["aircraftIconScale"].as<uint8_t>();
  if (!doc["aircraftTextScale"].isNull()) cfg->aircraftTextScale = doc["aircraftTextScale"].as<uint8_t>();
  if (!doc["aircraftLabelSpacing"].isNull()) cfg->aircraftLabelSpacing = doc["aircraftLabelSpacing"].as<uint8_t>();
  if (!doc["fontStyle"].isNull()) cfg->fontStyle = doc["fontStyle"].as<uint8_t>();
  if (!doc["displayRotation"].isNull()) cfg->displayRotation = doc["displayRotation"].as<uint8_t>() & 0x03;
  if (!doc["labelBackplateOpacity"].isNull()) cfg->labelBackplateOpacity = doc["labelBackplateOpacity"].as<uint8_t>();
  if (!doc["sweepSecondsPerRotation"].isNull()) cfg->sweepSecondsPerRotation = doc["sweepSecondsPerRotation"].as<uint8_t>();
  if (!doc["airportIconType"].isNull()) cfg->airportIconType = doc["airportIconType"].as<uint8_t>();
  if (!doc["airportLabelScale"].isNull()) cfg->airportLabelScale = doc["airportLabelScale"].as<uint8_t>();
  if (!doc["rangeRingStyle"].isNull()) cfg->rangeRingStyle = doc["rangeRingStyle"].as<uint8_t>();
  if (!doc["rangeRingThickness"].isNull()) cfg->rangeRingThickness = doc["rangeRingThickness"].as<uint8_t>();
  if (!doc["scopeEdgeThickness"].isNull()) cfg->scopeEdgeThickness = doc["scopeEdgeThickness"].as<uint8_t>();
  if (!doc["crosshairStyle"].isNull()) cfg->crosshairStyle = doc["crosshairStyle"].as<uint8_t>();
  if (!doc["crosshairThickness"].isNull()) cfg->crosshairThickness = doc["crosshairThickness"].as<uint8_t>();
  if (!doc["sweepFadeWidthDeg"].isNull()) cfg->sweepFadeWidthDeg = doc["sweepFadeWidthDeg"].as<uint8_t>();
  cfg->aircraftColor = jsonColor(doc["aircraftColor"], cfg->aircraftColor);
  cfg->sweepColor = jsonColor(doc["sweepColor"], cfg->sweepColor);
  cfg->trailColor = jsonColor(doc["trailColor"], cfg->trailColor);
  cfg->labelColor = jsonColor(doc["labelColor"], cfg->labelColor);
  cfg->detailLabelColor = jsonColor(doc["detailLabelColor"], cfg->detailLabelColor);
  cfg->detailBackgroundColor = jsonColor(doc["detailBackgroundColor"], cfg->detailBackgroundColor);
  cfg->altitudeLabelColor = jsonColor(doc["altitudeLabelColor"], cfg->altitudeLabelColor);
  cfg->speedLabelColor = jsonColor(doc["speedLabelColor"], cfg->speedLabelColor);
  cfg->landColor = jsonColor(doc["landColor"], cfg->landColor);
  cfg->waterColor = jsonColor(doc["waterColor"], cfg->waterColor);
  cfg->roadColor = jsonColor(doc["roadColor"], cfg->roadColor);
  cfg->airportColor = jsonColor(doc["airportColor"], cfg->airportColor);
  cfg->airportLabelColor = jsonColor(doc["airportLabelColor"], cfg->airportLabelColor);
  cfg->highlightColor = jsonColor(doc["highlightColor"], cfg->highlightColor);
  if (!doc["highlightCallsign"].isNull()) cfg->highlightCallsign = normalizeCallsign(doc["highlightCallsign"].as<String>());
  cfg->scopeBackgroundColor = jsonColor(doc["scopeBackgroundColor"], cfg->scopeBackgroundColor);
  cfg->scopeOutsideColor = jsonColor(doc["scopeOutsideColor"], cfg->scopeOutsideColor);
  cfg->mapCoastColor = jsonColor(doc["mapCoastColor"], cfg->mapCoastColor);
  cfg->mapBorderColor = jsonColor(doc["mapBorderColor"], cfg->mapBorderColor);
  cfg->mapWaterLineColor = jsonColor(doc["mapWaterLineColor"], cfg->mapWaterLineColor);
  cfg->rangeRingColor = jsonColor(doc["rangeRingColor"], cfg->rangeRingColor);
  cfg->crosshairColor = jsonColor(doc["crosshairColor"], cfg->crosshairColor);
  cfg->cardinalLabelColor = jsonColor(doc["cardinalLabelColor"], cfg->cardinalLabelColor);
  cfg->ordinalLabelColor = jsonColor(doc["ordinalLabelColor"], cfg->ordinalLabelColor);
  if (!doc["brightness"].isNull()) cfg->brightness = doc["brightness"].as<uint8_t>();
  if (!doc["adminPasswordHash"].isNull()) cfg->adminPasswordHash = doc["adminPasswordHash"].as<String>();
  if (!doc["localReceiverUrl"].isNull()) cfg->localReceiverUrl = doc["localReceiverUrl"].as<String>();
  const String units = doc["units"] | "";
  if (!units.isEmpty()) cfg->units = units == "metric" ? Units::Metric : Units::Nautical;
  const String theme = doc["theme"] | "";
  if (theme == "light") cfg->theme = ThemeMode::Light;
  else if (theme == "dark") cfg->theme = ThemeMode::Dark;
  else if (!theme.isEmpty()) cfg->theme = ThemeMode::AutoSun;
  const String provider = doc["providerMode"] | "";
  if (provider == "adsb_lol") cfg->providerMode = ProviderMode::AdsbLol;
  else if (provider == "airplanes_live") cfg->providerMode = ProviderMode::AirplanesLive;
  else if (provider == "opensky") cfg->providerMode = ProviderMode::OpenSky;
  else if (provider == "adsb_fi") cfg->providerMode = ProviderMode::AdsbFi;
  else if (!provider.isEmpty()) cfg->providerMode = ProviderMode::Automatic;
  const String style = doc["mapStyle"] | "";
  if (style == "osm_bright_grey" || style == "fr24_dark") cfg->mapStyle = MapStyle::OSMBrightGrey;
  else if (style == "osm_bright" || style == "high_contrast") cfg->mapStyle = MapStyle::OSMBright;
  else if (style == "positron") cfg->mapStyle = MapStyle::Positron;
  else if (!style.isEmpty()) cfg->mapStyle = MapStyle::DarkMatter;
  const String labelMode = doc["aircraftLabelMode"] | "";
  if (labelMode == "callsign") cfg->aircraftLabelMode = AircraftLabelMode::CallsignOnly;
  else if (labelMode == "full") cfg->aircraftLabelMode = AircraftLabelMode::Full;
  else if (labelMode == "off") cfg->aircraftLabelMode = AircraftLabelMode::Off;
  else if (!labelMode.isEmpty()) cfg->aircraftLabelMode = AircraftLabelMode::Basic;
  if (doc["enabledRangesNm"].is<JsonArrayConst>()) {
    cfg->enabledRangesNm.clear();
    for (uint16_t range : doc["enabledRangesNm"].as<JsonArrayConst>()) cfg->enabledRangesNm.push_back(range);
  } else {
    cfg->enabledRangesNm = {5, 10, 20, 40, 80, 160, 320};
  }
}

void applyStyleDefaults(AppConfig* cfg) {
  if (!cfg) return;
  const AppConfig defaults {};
  cfg->airportsEnabled = defaults.airportsEnabled;
  cfg->airportLabelsEnabled = defaults.airportLabelsEnabled;
  cfg->rangeRingsEnabled = defaults.rangeRingsEnabled;
  cfg->outerRangeRingEnabled = false;
  cfg->scopeEdgeEnabled = defaults.scopeEdgeEnabled;
  cfg->cardinalLabelsEnabled = defaults.cardinalLabelsEnabled;
  cfg->ordinalLabelsEnabled = defaults.ordinalLabelsEnabled;
  cfg->rangeRingLabelsEnabled = defaults.rangeRingLabelsEnabled;
  cfg->crosshairEnabled = defaults.crosshairEnabled;
  cfg->trailsEnabled = defaults.trailsEnabled;
  cfg->sweepLineEnabled = defaults.sweepLineEnabled;
  cfg->labelDensity = 10;
  cfg->aircraftLabelMode = defaults.aircraftLabelMode;
  cfg->brightness = defaults.brightness;
  cfg->mapStyle = defaults.mapStyle;
  cfg->mapBrightness = defaults.mapBrightness;
  cfg->aircraftIconScale = defaults.aircraftIconScale;
  cfg->aircraftTextScale = defaults.aircraftTextScale;
  cfg->aircraftLabelSpacing = defaults.aircraftLabelSpacing;
  cfg->fontStyle = defaults.fontStyle;
  cfg->labelBackplateOpacity = defaults.labelBackplateOpacity;
  cfg->sweepSecondsPerRotation = defaults.sweepSecondsPerRotation;
  cfg->airportIconType = defaults.airportIconType;
  cfg->airportLabelScale = defaults.airportLabelScale;
  cfg->rangeRingStyle = defaults.rangeRingStyle;
  cfg->rangeRingThickness = defaults.rangeRingThickness;
  cfg->scopeEdgeThickness = defaults.scopeEdgeThickness;
  cfg->crosshairStyle = defaults.crosshairStyle;
  cfg->crosshairThickness = defaults.crosshairThickness;
  cfg->sweepFadeWidthDeg = defaults.sweepFadeWidthDeg;
  cfg->aircraftColor = defaults.aircraftColor;
  cfg->sweepColor = defaults.sweepColor;
  cfg->trailColor = defaults.trailColor;
  cfg->labelColor = defaults.labelColor;
  cfg->detailLabelColor = defaults.detailLabelColor;
  cfg->detailBackgroundColor = defaults.detailBackgroundColor;
  cfg->altitudeLabelColor = defaults.altitudeLabelColor;
  cfg->speedLabelColor = defaults.speedLabelColor;
  cfg->landColor = defaults.landColor;
  cfg->waterColor = defaults.waterColor;
  cfg->roadColor = defaults.roadColor;
  cfg->airportColor = defaults.airportColor;
  cfg->airportLabelColor = defaults.airportLabelColor;
  cfg->highlightColor = defaults.highlightColor;
  cfg->scopeBackgroundColor = defaults.scopeBackgroundColor;
  cfg->scopeOutsideColor = defaults.scopeOutsideColor;
  cfg->mapCoastColor = defaults.mapCoastColor;
  cfg->mapBorderColor = defaults.mapBorderColor;
  cfg->mapWaterLineColor = defaults.mapWaterLineColor;
  cfg->rangeRingColor = defaults.rangeRingColor;
  cfg->crosshairColor = defaults.crosshairColor;
  cfg->cardinalLabelColor = defaults.cardinalLabelColor;
  cfg->ordinalLabelColor = defaults.ordinalLabelColor;
}

const uint8_t kEmbeddedPanel[] PROGMEM = {
#include "SettingsPanel.gz.inc"
};
}  // namespace

void WebServerApp::begin(ConfigManager* config, RadarEngine* radar, MapPackageManager* maps, ProviderManager* providers, BriefingService* briefing, FlightService* flight, RemoteControlService* remote) {
  config_ = config;
  radar_ = radar;
  maps_ = maps;
  providers_ = providers;
  flight_ = flight;
  remote_ = remote;
  server_.on("/api/remote/status",HTTP_GET,[this](AsyncWebServerRequest* req){
    if(!requireLocalRemoteSetup(req))return;
    req->send(200,"application/json",remote_?remote_->statusJson():"{\"paired\":false}");
  });
  server_.on("/api/remote/pair",HTTP_POST,[this](AsyncWebServerRequest* req){
    if(!requireLocalRemoteSetup(req))return;
    if(!remote_||!req->hasParam("relayUrl",true)||!req->hasParam("deviceId",true)||!req->hasParam("deviceToken",true)){
      req->send(400,"application/json","{\"ok\":false,\"error\":\"Pairing fields missing\"}");return;
    }
    const bool ok=remote_->pair(req->getParam("relayUrl",true)->value().c_str(),req->getParam("deviceId",true)->value().c_str(),req->getParam("deviceToken",true)->value().c_str());
    req->send(ok?200:400,"application/json",ok?"{\"ok\":true}":"{\"ok\":false,\"error\":\"Invalid pairing or storage unavailable\"}");
  });
  server_.on("/api/remote/phone-link",HTTP_POST,[this](AsyncWebServerRequest* req){
    if(!requireLocalRemoteSetup(req))return;
    const bool ok=remote_&&req->hasParam("editorUrl",true)&&remote_->setPhoneLink(req->getParam("editorUrl",true)->value().c_str());
    req->send(ok?200:400,"application/json",ok?"{\"ok\":true}":"{\"ok\":false,\"error\":\"Invalid phone link or storage unavailable\"}");
  });
  server_.on("/api/remote/unpair",HTTP_POST,[this](AsyncWebServerRequest* req){
    if(!requireLocalRemoteSetup(req))return;
    const bool ok=remote_&&remote_->unpair();req->send(ok?200:500,"application/json",ok?"{\"ok\":true}":"{\"ok\":false}");
  });
  server_.on("/api/flight/atlas",HTTP_GET,[](AsyncWebServerRequest* req){
    if(!requireLocalRemoteSetup(req))return;
    JsonDocument doc;doc["state"]=atlasInstallState.load();doc["busy"]=atlasBusy.load();doc["active"]=microRadarSmokeAtlasReady();
    String out;serializeJson(doc,out);req->send(200,"application/json",out);
  });
  server_.on("/api/flight",HTTP_GET,[this](AsyncWebServerRequest* req) {
    flight::Snapshot data;
    if (flight_) flight_->snapshot(&data);
    JsonDocument doc;
    doc["status"]=flight::phaseLabel(data.phase);
    const auto display=flight::displayPosition(data,millis());
    if (display.estimated) doc["status"]=flight::estimateLabel(display.approximation);
    doc["message"]=data.message;
    doc["flight"]=data.target.number;
    doc["dateUtc"]=data.target.date;
    doc["callsign"]=data.callsign;
    doc["hex"]=data.hex;
    doc["hasPosition"]=data.hasPosition;
    doc["adscHttpStatus"]=data.adscHttpStatus;
    doc["adscCheckedAt"]=data.adscCheckedAt;
    doc["source"]=flight::sourceUrl(data.source);
    doc["adsbFiHttpStatus"]=data.adsbFiHttpStatus;
    doc["adsbFiCheckedAt"]=data.adsbFiCheckedAt;
    doc["fallbackHttpStatus"]=data.fallbackHttpStatus;
    doc["fallbackCheckedAt"]=data.fallbackCheckedAt;
    doc["airframesHttpStatus"]=data.airframesHttpStatus;
    doc["airframesCheckedAt"]=data.airframesCheckedAt;
    doc["airframesNextAt"]=data.airframesNextAt;
    doc["pollIntervalSec"]=120;
    doc["airframesFlightId"]=data.airframesFlightId;
    doc["departedAt"]=data.departedAt;
    doc["departurePlan"]=data.departurePlan;
    doc["arrivalPlan"]=data.arrivalPlan;
    doc["arrivalEstimate"]=data.arrivalEstimate;
    doc["arrivedAt"]=data.arrivedAt;
    doc["arrivalHttpStatus"]=data.arrivalHttpStatus;
    doc["arrivalCheckedAt"]=data.arrivalCheckedAt;
    if (data.source==flight::Source::AvioAdsc) doc["license"]="CC BY-NC 4.0";
    doc["routeIsReferenceOnly"]=true;
    doc["rendererRevision"]=microRadarSmokeRendererRevision();
    doc["atlasReady"]=microRadarSmokeAtlasReady();
    doc["reliefReady"]=flightReliefLoaded();
    doc["globePreviewBuildUs"]=microRadarSmokeGlobePreviewMicros();
    doc["idleEarthFrames"]=microRadarSmokeIdleFrames();
    doc["idleEarthRenderUs"]=microRadarSmokeIdleMicros();
    if (data.hasRoute) { doc["origin"]=data.origin; doc["destination"]=data.destination;
      doc["originCity"]=data.originCity;doc["destinationCity"]=data.destinationCity;
      doc["originCountry"]=data.originCountry;doc["destinationCountry"]=data.destinationCountry; }
    if (data.hasPosition) {
      doc["latitude"]=data.position.latitude; doc["longitude"]=data.position.longitude;
      const uint32_t age=flight::positionAge(data,millis());
      if (age!=UINT32_MAX) doc["positionAgeSec"]=age;
      if (data.position.hasAltitude) doc["altitudeFt"]=data.position.altitudeFt;
      if (data.position.hasSpeed) doc["groundSpeedKt"]=data.position.speedKt;
      if (data.position.hasTrack) doc["trackDeg"]=data.position.trackDeg;
      const auto displayed=flight::displayPosition(data,millis());
      doc["estimated"]=displayed.estimated;
      doc["estimatePaused"]=displayed.limited;
      doc["approximationLevel"]=displayed.approximation;
      doc["approximationIsAgeBased"]=true;
      if(data.hasLastAltitude) {
        doc["lastAltitudeFt"]=data.lastAltitudeFt;
        doc["lastAltitudeAgeSec"]=flight::lastAltitudeAge(data,millis());
      }
      doc["displayLatitude"]=displayed.position.latitude;
      doc["displayLongitude"]=displayed.position.longitude;
      if(displayed.position.hasTrack)doc["displayTrackDeg"]=displayed.position.trackDeg;
      doc["motionDerived"]=data.position.motionDerived;
    }
    String out;
    serializeJson(doc,out);
    req->send(200,"application/json",out);
  });
  briefing_ = briefing;
  server_.on("/api/briefing", HTTP_GET, [this](AsyncWebServerRequest* req) {
    const auto cfg=config_->get();
    req->send(briefing_ && briefing_->ready()?200:503,"application/json",briefing_?briefing_->statusJson(cfg.homeLat,cfg.homeLon):"{}");
  });
  DefaultHeaders::Instance().addHeader("Cache-Control", "no-store");
  server_.on("/api/status", HTTP_GET, [this](AsyncWebServerRequest* req) {
    JsonDocument doc;
    const auto cfg = config_->get();
    writeFlightConfig(doc,cfg);
    writeSetupProgress(doc,cfg);
    if(remote_){JsonDocument status;deserializeJson(status,remote_->statusJson());doc["remote"]=status.as<JsonVariantConst>();}
    if (flight_) {
      flight::Snapshot followed;
      flight_->snapshot(&followed);
      doc["followStatus"]=flight::phaseLabel(followed.phase);
    }
    const auto status = providers_->status();
    doc["version"] = MICRO_RADAR_VERSION;
    doc["rangeNm"] = radar_->rangeNm();
    doc["mapEnabled"] = radar_->mapEnabled();
    doc["airportsEnabled"] = cfg.airportsEnabled;
    doc["airportLabelsEnabled"] = cfg.airportLabelsEnabled;
    doc["rangeRingsEnabled"] = cfg.rangeRingsEnabled;
    doc["outerRangeRingEnabled"] = false;
    doc["scopeEdgeEnabled"] = cfg.scopeEdgeEnabled;
    doc["cardinalLabelsEnabled"] = cfg.cardinalLabelsEnabled;
    doc["ordinalLabelsEnabled"] = cfg.ordinalLabelsEnabled;
    doc["rangeRingLabelsEnabled"] = cfg.rangeRingLabelsEnabled;
    doc["crosshairEnabled"] = cfg.crosshairEnabled;
    doc["showGroundAircraft"] = cfg.showGroundAircraft;
    doc["sweepLineEnabled"] = cfg.sweepLineEnabled;
    doc["aircraftVisible"] = radar_->visibleAircraftCount();
    doc["locationName"] = cfg.locationName;
    doc["homeLat"] = cfg.homeLat;
    doc["homeLon"] = cfg.homeLon;
    doc["wifiSsid"] = cfg.wifiSsid;
    doc["wifiConnected"] = WiFi.status() == WL_CONNECTED;
    doc["connectedSsid"] = WiFi.status() == WL_CONNECTED ? WiFi.SSID() : String();
    doc["stationIp"] = WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString() : "";
    const bool apActive = (WiFi.getMode() & WIFI_AP) != 0;
    doc["setupApActive"] = apActive;
    doc["setupIp"] = apActive ? WiFi.softAPIP().toString() : "";
    doc["fsTotal"] = LittleFS.totalBytes();
    doc["fsUsed"] = LittleFS.usedBytes();
    doc["providerStatus"] = status.message;
    doc["localReceiverUrl"] = cfg.localReceiverUrl;
    doc["geoapifyKeyConfigured"] = !cfg.geoapifyApiKey.isEmpty();
    doc["airframesKeyConfigured"] = !cfg.airframesApiKey.isEmpty();
    doc["mapBrightness"] = cfg.mapBrightness;
    doc["units"] = cfg.units == Units::Metric ? "metric" : "nm";
    doc["theme"] = cfg.theme == ThemeMode::Light ? "light" : cfg.theme == ThemeMode::Dark ? "dark" : "auto";
    doc["providerMode"] = cfg.providerMode == ProviderMode::AdsbLol
                              ? "adsb_lol"
                              : cfg.providerMode == ProviderMode::AirplanesLive ? "airplanes_live"
                              : cfg.providerMode == ProviderMode::OpenSky       ? "opensky"
                              : cfg.providerMode == ProviderMode::AdsbFi        ? "adsb_fi"
                                                                                 : "auto";
    doc["mapStyle"] = cfg.mapStyle == MapStyle::OSMBrightGrey
                          ? "osm_bright_grey"
                          : cfg.mapStyle == MapStyle::OSMBright ? "osm_bright" : cfg.mapStyle == MapStyle::Positron ? "positron" : "dark_matter";
    doc["aircraftLabelMode"] = cfg.aircraftLabelMode == AircraftLabelMode::CallsignOnly
                                   ? "callsign"
                                   : cfg.aircraftLabelMode == AircraftLabelMode::Full ? "full" : cfg.aircraftLabelMode == AircraftLabelMode::Off ? "off" : "basic";
    doc["highlightCallsign"] = cfg.highlightCallsign;
    doc["highlightColor"] = colorToHex(cfg.highlightColor);
    doc["timeZone"] = cfg.timeZone;
    doc["trailsEnabled"] = cfg.trailsEnabled;
    doc["labelDensity"] = 10;
    doc["uiScale"] = cfg.uiScale;
    doc["aircraftIconScale"] = cfg.aircraftIconScale;
    doc["aircraftTextScale"] = cfg.aircraftTextScale;
    doc["aircraftLabelSpacing"] = cfg.aircraftLabelSpacing;
    doc["fontStyle"] = cfg.fontStyle;
    doc["displayRotation"] = cfg.displayRotation;
    doc["labelBackplateOpacity"] = cfg.labelBackplateOpacity;
    doc["sweepSecondsPerRotation"] = cfg.sweepSecondsPerRotation;
    doc["airportIconType"] = cfg.airportIconType;
    doc["airportLabelScale"] = cfg.airportLabelScale;
    doc["rangeRingStyle"] = cfg.rangeRingStyle;
    doc["rangeRingThickness"] = cfg.rangeRingThickness;
    doc["scopeEdgeThickness"] = cfg.scopeEdgeThickness;
    doc["crosshairStyle"] = cfg.crosshairStyle;
    doc["crosshairThickness"] = cfg.crosshairThickness;
    doc["sweepFadeWidthDeg"] = cfg.sweepFadeWidthDeg;
    doc["aircraftColor"] = colorToHex(cfg.aircraftColor);
    doc["sweepColor"] = colorToHex(cfg.sweepColor);
    doc["trailColor"] = colorToHex(cfg.trailColor);
    doc["labelColor"] = colorToHex(cfg.labelColor);
    doc["detailLabelColor"] = colorToHex(cfg.detailLabelColor);
    doc["detailBackgroundColor"] = colorToHex(cfg.detailBackgroundColor);
    doc["altitudeLabelColor"] = colorToHex(cfg.altitudeLabelColor);
    doc["speedLabelColor"] = colorToHex(cfg.speedLabelColor);
    doc["landColor"] = colorToHex(cfg.landColor);
    doc["waterColor"] = colorToHex(cfg.waterColor);
    doc["roadColor"] = colorToHex(cfg.roadColor);
    doc["airportColor"] = colorToHex(cfg.airportColor);
    doc["airportLabelColor"] = colorToHex(cfg.airportLabelColor);
    doc["scopeBackgroundColor"] = colorToHex(cfg.scopeBackgroundColor);
    doc["scopeOutsideColor"] = colorToHex(cfg.scopeOutsideColor);
    doc["mapCoastColor"] = colorToHex(cfg.mapCoastColor);
    doc["mapBorderColor"] = colorToHex(cfg.mapBorderColor);
    doc["mapWaterLineColor"] = colorToHex(cfg.mapWaterLineColor);
    doc["rangeRingColor"] = colorToHex(cfg.rangeRingColor);
    doc["crosshairColor"] = colorToHex(cfg.crosshairColor);
    doc["cardinalLabelColor"] = colorToHex(cfg.cardinalLabelColor);
    doc["ordinalLabelColor"] = colorToHex(cfg.ordinalLabelColor);
    doc["brightness"] = cfg.brightness;
    JsonArray enabled = doc["enabledRangesNm"].to<JsonArray>();
    for (uint16_t range : cfg.enabledRangesNm) enabled.add(range);
    doc["freeHeap"] = ESP.getFreeHeap();
    doc["freePsram"] = ESP.getFreePsram();
    doc["largestFreeHeap"] = ESP.getMaxAllocHeap();
    doc["uptimeMs"] = millis();
    doc["resetReason"] = static_cast<int>(esp_reset_reason());
    JsonObject map = doc["map"].to<JsonObject>();
    map["status"] = maps_->statusText();
    map["attribution"] = "";
    String out;
    serializeJson(doc, out);
    req->send(200, "application/json", out);
  });

  server_.on("/api/map/status", HTTP_GET, [this](AsyncWebServerRequest* req) {
    req->send(200, "application/json", maps_->statusJson());
  });

  server_.on("/api/wifi/scan", HTTP_GET, [this](AsyncWebServerRequest* req) {
    JsonDocument doc;
    JsonArray networks = doc["networks"].to<JsonArray>();
    int found = WiFi.scanComplete();
    if (found == WIFI_SCAN_RUNNING) {
      doc["scanning"] = true;
      String out;
      serializeJson(doc, out);
      req->send(200, "application/json", out);
      return;
    }
    if (found < 0) {
      WiFi.scanDelete();
      Serial.println("Wi-Fi scan: starting async scan");
      WiFi.scanNetworks(true, false);
      doc["scanning"] = true;
      String out;
      serializeJson(doc, out);
      req->send(200, "application/json", out);
      return;
    }
    doc["scanning"] = false;
    doc["found"] = found;
    Serial.printf("Wi-Fi scan: complete found=%d\n", found);
    uint8_t added = 0;
    for (int i = 0; i < found && added < 20; ++i) {
      const String ssidValue = WiFi.SSID(i);
      if (ssidValue.isEmpty()) continue;
      bool duplicate = false;
      for (JsonObjectConst existing : networks) {
        const char* existingSsid = existing["ssid"] | "";
        if (ssidValue == existingSsid) {
          duplicate = true;
          break;
        }
      }
      if (duplicate) continue;
      JsonObject item = networks.add<JsonObject>();
      item["ssid"] = ssidValue;
      item["rssi"] = WiFi.RSSI(i);
      item["secure"] = WiFi.encryptionType(i) != WIFI_AUTH_OPEN;
      ++added;
    }
    WiFi.scanDelete();
    String out;
    serializeJson(doc, out);
    req->send(200, "application/json", out);
  });

  server_.on("/api/map/retry", HTTP_POST, [this](AsyncWebServerRequest* req) {
    if (!requireAuth(req, config_)) return;
    const AppConfig cfg = config_->get();
    const bool ok = maps_->retryDownloadForLocation(cfg.homeLat, cfg.homeLon, cfg.rangeNm, cfg.geoapifyApiKey, cfg.mapStyle);
    req->send(ok ? 200 : 500, "application/json", ok ? "{\"ok\":true}" : "{\"ok\":false}");
  });

  server_.on("/api/diagnostics", HTTP_GET, [this](AsyncWebServerRequest* req) {
    if (!requireAuth(req, config_)) return;
    JsonDocument doc;
    const AppConfig cfg = config_->get();
    doc["version"] = MICRO_RADAR_VERSION;
    doc["uptimeMs"] = millis();
    doc["resetReason"] = static_cast<int>(esp_reset_reason());
    doc["freeHeap"] = ESP.getFreeHeap();
    doc["largestFreeHeap"] = ESP.getMaxAllocHeap();
    doc["freePsram"] = ESP.getFreePsram();
    doc["wifiConnected"] = WiFi.status() == WL_CONNECTED;
    doc["stationIp"] = WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString() : "";
    const bool apActive = (WiFi.getMode() & WIFI_AP) != 0;
    doc["setupApActive"] = apActive;
    doc["setupIp"] = apActive ? WiFi.softAPIP().toString() : "";
    doc["rangeNm"] = radar_->rangeNm();
    doc["aircraftVisible"] = radar_->visibleAircraftCount();
    doc["providerStatus"] = providers_->status().message;
    doc["locationName"] = cfg.locationName;
    doc["homeLat"] = cfg.homeLat;
    doc["homeLon"] = cfg.homeLon;
    JsonDocument mapDoc;
    deserializeJson(mapDoc, maps_->statusJson());
    doc["map"] = mapDoc.as<JsonVariant>();
    String out;
    serializeJsonPretty(doc, out);
    AsyncWebServerResponse* res = req->beginResponse(200, "application/json", out);
    res->addHeader("Content-Disposition", "attachment; filename=desktop-airspace-diagnostics.json");
    req->send(res);
  });

  server_.on("/api/flight/atlas",HTTP_POST,
      [](AsyncWebServerRequest* req) {
        if(req->getResponse() || !requireLocalRemoteSetup(req))return;
        auto* upload=static_cast<AtlasUpload*>(req->_tempObject);
        if(!upload || upload->failed || upload->received!=upload->expected) {
          req->send(400,"application/json","{\"ok\":false,\"error\":\"Invalid atlas size, header or checksum\"}");return;
        }
        req->_tempObject=nullptr;atlasInstallState=2;
        if(xTaskCreate(installAtlasTask,"atlas_install",4096,upload,1,nullptr)!=pdPASS) {
          heap_caps_free(upload->bytes);free(upload);atlasBusy=false;atlasInstallState=6;req->send(503);return;
        }
        req->send(202,"application/json","{\"ok\":true,\"pending\":true}");
      },nullptr,
      [](AsyncWebServerRequest* req,uint8_t* data,size_t len,size_t index,size_t total) {
        if(req->getResponse())return;
        if(index==0) {
          if(!requireLocalRemoteSetup(req))return;
          if((!flight::atlasSize(total) && total!=flight::kReliefBytes) || req->contentType()!="application/octet-stream") {
            req->send(400,"application/json","{\"ok\":false,\"error\":\"Exact binary atlas required\"}");return;
          }
          if(atlasBusy.exchange(true)){req->send(409);return;}
          atlasInstallState=1;
          auto* upload=static_cast<AtlasUpload*>(calloc(1,sizeof(AtlasUpload)));req->_tempObject=upload;
          if(!upload){atlasBusy=false;atlasInstallState=6;req->send(503);return;}
          upload->expected=total;
          upload->bytes=static_cast<uint8_t*>(heap_caps_malloc(total,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
          req->onDisconnect([req](){auto* u=static_cast<AtlasUpload*>(req->_tempObject);if(u&&u->bytes){heap_caps_free(u->bytes);u->bytes=nullptr;atlasInstallState=6;atlasBusy=false;}});
          if(!upload->bytes){atlasBusy=false;atlasInstallState=6;req->send(503);return;}
        }
        auto* upload=static_cast<AtlasUpload*>(req->_tempObject);
        if(!upload || !upload->bytes)return;
        if(index!=upload->received || len>upload->expected-upload->received){upload->failed=true;return;}
        if(!upload->failed){memcpy(upload->bytes+index,data,len);upload->received+=len;}
      });

  server_.on(
      "/api/ota", HTTP_POST,
      [this](AsyncWebServerRequest* req) {
        if (!requireAuth(req, config_)) return;
        const bool ok = !Update.hasError();
        req->send(ok ? 200 : 500, "application/json", ok ? "{\"ok\":true,\"rebooting\":true}" : "{\"ok\":false,\"error\":\"ota failed\"}");
        if (ok) {
          xTaskCreate(
              [](void*) {
                delay(900);
                ESP.restart();
              },
              "ota_reboot", 2048, nullptr, 1, nullptr);
        }
      },
      [](AsyncWebServerRequest*, const String& filename, size_t index, uint8_t* data, size_t len, bool final) {
        if (index == 0) {
          Serial.printf("OTA upload start: %s\n", filename.c_str());
          if (!Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH)) {
            Update.printError(Serial);
          }
        }
        if (!Update.hasError()) {
          if (Update.write(data, len) != len) {
            Update.printError(Serial);
          }
        }
        if (final) {
          if (Update.end(true)) {
            Serial.printf("OTA upload complete: %u bytes\n", static_cast<unsigned>(index + len));
          } else {
            Update.printError(Serial);
          }
        }
      });

  server_.on("/api/range/next", HTTP_POST, [this](AsyncWebServerRequest* req) {
    if (!requireAuth(req, config_)) return;
    const uint16_t range = radar_->nextRange();
    AppConfig cfg = config_->get();
    cfg.rangeNm = range;
    config_->saveAtomic(cfg);
    req->send(200, "application/json", "{\"ok\":true}");
  });

  server_.on("/api/range/previous", HTTP_POST, [this](AsyncWebServerRequest* req) {
    if (!requireAuth(req, config_)) return;
    const uint16_t range = radar_->previousRange();
    AppConfig cfg = config_->get();
    cfg.rangeNm = range;
    config_->saveAtomic(cfg);
    req->send(200, "application/json", "{\"ok\":true}");
  });

  server_.on("/api/map/toggle", HTTP_POST, [this](AsyncWebServerRequest* req) {
    if (!requireAuth(req, config_)) return;
    const bool enabled = radar_->toggleMap();
    AppConfig cfg = config_->get();
    cfg.mapEnabled = enabled;
    config_->saveAtomic(cfg);
    req->send(200, "application/json", "{\"ok\":true}");
  });

  // Register the specific export route before the prefix-matching config route.
  server_.on("/api/config/export", HTTP_GET, [this](AsyncWebServerRequest* req) {
    if (!requireAuth(req, config_)) return;
    if (!LittleFS.exists("/config.json")) {
      req->send(404, "application/json", "{\"ok\":false,\"error\":\"configuration file not found\"}");
      return;
    }
    File file = LittleFS.open("/config.json", "r");
    if (!file) {
      req->send(500, "application/json", "{\"ok\":false,\"error\":\"export failed\"}");
      return;
    }
    JsonDocument doc;
    const auto error = deserializeJson(doc, file);
    file.close();
    if (error) {
      req->send(500, "application/json", "{\"ok\":false,\"error\":\"export failed\"}");
      return;
    }
    redactConfigSecrets(doc);
    String out;
    serializeJsonPretty(doc, out);
    AsyncWebServerResponse* res = req->beginResponse(200, "application/json", out);
    res->addHeader("Content-Disposition", "attachment; filename=\"desktop-airspace-preferences.json\"");
    res->addHeader("Cache-Control", "no-store");
    req->send(res);
  });

  server_.on("/api/config", HTTP_GET, [this](AsyncWebServerRequest* req) {
    const auto cfg = config_->get();
    JsonDocument doc;
    writeFlightConfig(doc,cfg);
    writeSetupProgress(doc,cfg);
    doc["wifiSsid"] = cfg.wifiSsid;
    doc["homeLat"] = cfg.homeLat;
    doc["homeLon"] = cfg.homeLon;
    doc["locationName"] = cfg.locationName;
    doc["timeZone"] = cfg.timeZone;
    doc["localReceiverUrl"] = cfg.localReceiverUrl;
    doc["geoapifyKeyConfigured"] = !cfg.geoapifyApiKey.isEmpty();
    doc["airframesKeyConfigured"] = !cfg.airframesApiKey.isEmpty();
    doc["rangeNm"] = cfg.rangeNm;
    doc["mapEnabled"] = cfg.mapEnabled;
    doc["airportsEnabled"] = cfg.airportsEnabled;
    doc["airportLabelsEnabled"] = cfg.airportLabelsEnabled;
    doc["rangeRingsEnabled"] = cfg.rangeRingsEnabled;
    doc["outerRangeRingEnabled"] = false;
    doc["scopeEdgeEnabled"] = cfg.scopeEdgeEnabled;
    doc["cardinalLabelsEnabled"] = cfg.cardinalLabelsEnabled;
    doc["ordinalLabelsEnabled"] = cfg.ordinalLabelsEnabled;
    doc["rangeRingLabelsEnabled"] = cfg.rangeRingLabelsEnabled;
    doc["crosshairEnabled"] = cfg.crosshairEnabled;
    doc["showGroundAircraft"] = cfg.showGroundAircraft;
    doc["trailsEnabled"] = cfg.trailsEnabled;
    doc["sweepLineEnabled"] = cfg.sweepLineEnabled;
    doc["labelDensity"] = 10;
    doc["uiScale"] = cfg.uiScale;
    doc["aircraftIconScale"] = cfg.aircraftIconScale;
    doc["aircraftTextScale"] = cfg.aircraftTextScale;
    doc["aircraftLabelSpacing"] = cfg.aircraftLabelSpacing;
    doc["fontStyle"] = cfg.fontStyle;
    doc["displayRotation"] = cfg.displayRotation;
    doc["labelBackplateOpacity"] = cfg.labelBackplateOpacity;
    doc["sweepSecondsPerRotation"] = cfg.sweepSecondsPerRotation;
    doc["airportIconType"] = cfg.airportIconType;
    doc["airportLabelScale"] = cfg.airportLabelScale;
    doc["rangeRingStyle"] = cfg.rangeRingStyle;
    doc["rangeRingThickness"] = cfg.rangeRingThickness;
    doc["scopeEdgeThickness"] = cfg.scopeEdgeThickness;
    doc["crosshairStyle"] = cfg.crosshairStyle;
    doc["crosshairThickness"] = cfg.crosshairThickness;
    doc["sweepFadeWidthDeg"] = cfg.sweepFadeWidthDeg;
    doc["aircraftColor"] = colorToHex(cfg.aircraftColor);
    doc["sweepColor"] = colorToHex(cfg.sweepColor);
    doc["trailColor"] = colorToHex(cfg.trailColor);
    doc["labelColor"] = colorToHex(cfg.labelColor);
    doc["detailLabelColor"] = colorToHex(cfg.detailLabelColor);
    doc["detailBackgroundColor"] = colorToHex(cfg.detailBackgroundColor);
    doc["altitudeLabelColor"] = colorToHex(cfg.altitudeLabelColor);
    doc["speedLabelColor"] = colorToHex(cfg.speedLabelColor);
    doc["landColor"] = colorToHex(cfg.landColor);
    doc["waterColor"] = colorToHex(cfg.waterColor);
    doc["roadColor"] = colorToHex(cfg.roadColor);
    doc["airportColor"] = colorToHex(cfg.airportColor);
    doc["airportLabelColor"] = colorToHex(cfg.airportLabelColor);
    doc["scopeBackgroundColor"] = colorToHex(cfg.scopeBackgroundColor);
    doc["scopeOutsideColor"] = colorToHex(cfg.scopeOutsideColor);
    doc["mapCoastColor"] = colorToHex(cfg.mapCoastColor);
    doc["mapBorderColor"] = colorToHex(cfg.mapBorderColor);
    doc["mapWaterLineColor"] = colorToHex(cfg.mapWaterLineColor);
    doc["rangeRingColor"] = colorToHex(cfg.rangeRingColor);
    doc["crosshairColor"] = colorToHex(cfg.crosshairColor);
    doc["cardinalLabelColor"] = colorToHex(cfg.cardinalLabelColor);
    doc["ordinalLabelColor"] = colorToHex(cfg.ordinalLabelColor);
    doc["units"] = cfg.units == Units::Metric ? "metric" : "nm";
    doc["theme"] = cfg.theme == ThemeMode::Light ? "light" : cfg.theme == ThemeMode::Dark ? "dark" : "auto";
    doc["providerMode"] = cfg.providerMode == ProviderMode::AdsbLol
                              ? "adsb_lol"
                              : cfg.providerMode == ProviderMode::AirplanesLive ? "airplanes_live"
                              : cfg.providerMode == ProviderMode::OpenSky       ? "opensky"
                              : cfg.providerMode == ProviderMode::AdsbFi        ? "adsb_fi"
                                                                                 : "auto";
    doc["mapBrightness"] = cfg.mapBrightness;
    doc["mapStyle"] = cfg.mapStyle == MapStyle::OSMBrightGrey
                          ? "osm_bright_grey"
                          : cfg.mapStyle == MapStyle::OSMBright ? "osm_bright" : cfg.mapStyle == MapStyle::Positron ? "positron" : "dark_matter";
    doc["aircraftLabelMode"] = cfg.aircraftLabelMode == AircraftLabelMode::CallsignOnly
                                   ? "callsign"
                                   : cfg.aircraftLabelMode == AircraftLabelMode::Full ? "full" : cfg.aircraftLabelMode == AircraftLabelMode::Off ? "off" : "basic";
    doc["highlightCallsign"] = cfg.highlightCallsign;
    doc["highlightColor"] = colorToHex(cfg.highlightColor);
    String out;
    serializeJson(doc, out);
    req->send(200, "application/json", out);
  });

  server_.on(
      "/api/config/import", HTTP_POST,
      [this](AsyncWebServerRequest* req) {
        if (!requireAuth(req, config_)) {
          configImportBody = "";
          return;
        }
        JsonDocument doc;
        const DeserializationError parseError = deserializeJson(doc, configImportBody);
        configImportBody = "";
        if (parseError != DeserializationError::Ok) {
          JsonDocument resDoc;
          resDoc["ok"] = false;
          resDoc["error"] = "invalid preferences JSON";
          String out;
          serializeJson(resDoc, out);
          req->send(400, "application/json", out);
          return;
        }

        const AppConfig oldCfg = config_->get();
        AppConfig cfg = oldCfg;
        applyConfigImport(doc, &cfg);

        String error;
        if (!config_->validate(cfg, &error)) {
          JsonDocument resDoc;
          resDoc["ok"] = false;
          resDoc["error"] = error;
          String out;
          serializeJson(resDoc, out);
          req->send(400, "application/json", out);
          return;
        }

        const bool ok = config_->saveAtomic(cfg);
        if (ok) {
          radar_->configure(cfg);
          providers_->configure(cfg.providerMode, cfg.localReceiverUrl);
        }
        req->send(ok ? 200 : 500, "application/json", ok ? "{\"ok\":true,\"rebootRequired\":true}" : "{\"ok\":false,\"error\":\"save failed\"}");
      },
      nullptr,
      [](AsyncWebServerRequest* req, uint8_t* data, size_t len, size_t index, size_t total) {
        (void)req;
        if (index == 0) configImportBody = "";
        if (total > 12000) return;
        configImportBody.concat(reinterpret_cast<const char*>(data), len);
      });

  server_.on("/api/style-reset", HTTP_POST, [this](AsyncWebServerRequest* req) {
    if (!requireAuth(req, config_)) return;
    AppConfig cfg = config_->get();
    applyStyleDefaults(&cfg);

    String error;
    if (!config_->validate(cfg, &error)) {
      JsonDocument doc;
      doc["ok"] = false;
      doc["error"] = error;
      String out;
      serializeJson(doc, out);
      req->send(400, "application/json", out);
      return;
    }

    const bool ok = config_->saveAtomic(cfg);
    if (ok) radar_->configure(cfg);
    req->send(ok ? 200 : 500, "application/json", ok ? "{\"ok\":true}" : "{\"ok\":false,\"error\":\"save failed\"}");
  });

  server_.on("/api/config", HTTP_POST, [this](AsyncWebServerRequest* req) {
    if (!requireAuth(req, config_)) return;
    if ((req->hasParam("airframesApiKey",true) || req->hasParam("clearAirframesApiKey",true)) && !requireLocalRemoteSetup(req)) return;
    AppConfig cfg = config_->get();
    if (req->hasParam("ssid", true)) {
      const String ssid = req->getParam("ssid", true)->value();
      if (ssid != cfg.wifiSsid) cfg.wifiPassword = "";
      cfg.wifiSsid = ssid;
    }
    if (req->hasParam("password", true)) {
      String password = req->getParam("password", true)->value();
      // Only an explicit Wi-Fi save clears a password for an open network.
      if (!password.isEmpty() || req->hasParam("wifiUpdate", true)) cfg.wifiPassword = password;
    }
    if (req->hasParam("adminPassword", true)) {
      String password = req->getParam("adminPassword", true)->value();
      if (!password.isEmpty()) cfg.adminPasswordHash = sha256Hex(password);
    }
    if (req->hasParam("lat", true)) {
      double parsed = 0;
      if (!parseFiniteDouble(req->getParam("lat", true)->value(), &parsed)) {
        req->send(400, "application/json", "{\"ok\":false,\"error\":\"invalid latitude\"}");
        return;
      }
      cfg.homeLat = parsed;
    }
    if (req->hasParam("lon", true)) {
      double parsed = 0;
      if (!parseFiniteDouble(req->getParam("lon", true)->value(), &parsed)) {
        req->send(400, "application/json", "{\"ok\":false,\"error\":\"invalid longitude\"}");
        return;
      }
      cfg.homeLon = parsed;
    }
    if (req->hasParam("name", true)) cfg.locationName = req->getParam("name", true)->value();
    if (req->hasParam("timezone", true)) cfg.timeZone = req->getParam("timezone", true)->value();
    if (req->hasParam("localReceiverUrl", true)) cfg.localReceiverUrl = req->getParam("localReceiverUrl", true)->value();
    const String newGeoapifyKey = req->hasParam("geoapifyApiKey", true) ? req->getParam("geoapifyApiKey", true)->value() : String();
    updateConfigSecret(cfg.geoapifyApiKey, newGeoapifyKey, req->hasParam("clearGeoapifyApiKey", true));
    String newAirframesKey=req->hasParam("airframesApiKey",true) ? req->getParam("airframesApiKey",true)->value() : String();
    newAirframesKey.trim();
    updateConfigSecret(cfg.airframesApiKey,newAirframesKey,req->hasParam("clearAirframesApiKey",true));
    if (req->hasParam("mapBrightness", true)) cfg.mapBrightness = static_cast<uint8_t>(req->getParam("mapBrightness", true)->value().toInt());
    if (req->hasParam("rangeNm", true)) {
      int requestedRange = req->getParam("rangeNm", true)->value().toInt();
      requestedRange = requestedRange < 5 ? 5 : requestedRange > 320 ? 320 : requestedRange;
      cfg.rangeNm = static_cast<uint16_t>(((requestedRange + 2) / 5) * 5);
    }
    cfg.mapEnabled = true;
    const bool partialSave = req->hasParam("partial", true);
    cfg.airportsEnabled = submittedConfigToggle(req->hasParam("airportsEnabled",true),req->hasParam("airportsEnabled",true) ? req->getParam("airportsEnabled",true)->value().c_str() : "",partialSave,cfg.airportsEnabled);
    cfg.airportLabelsEnabled = submittedConfigToggle(req->hasParam("airportLabelsEnabled",true),req->hasParam("airportLabelsEnabled",true) ? req->getParam("airportLabelsEnabled",true)->value().c_str() : "",partialSave,cfg.airportLabelsEnabled);
    cfg.rangeRingsEnabled = submittedConfigToggle(req->hasParam("rangeRingsEnabled",true),req->hasParam("rangeRingsEnabled",true) ? req->getParam("rangeRingsEnabled",true)->value().c_str() : "",partialSave,cfg.rangeRingsEnabled);
    cfg.outerRangeRingEnabled = false;
    cfg.scopeEdgeEnabled = submittedConfigToggle(req->hasParam("scopeEdgeEnabled",true),req->hasParam("scopeEdgeEnabled",true) ? req->getParam("scopeEdgeEnabled",true)->value().c_str() : "",partialSave,cfg.scopeEdgeEnabled);
    cfg.cardinalLabelsEnabled = submittedConfigToggle(req->hasParam("cardinalLabelsEnabled",true),req->hasParam("cardinalLabelsEnabled",true) ? req->getParam("cardinalLabelsEnabled",true)->value().c_str() : "",partialSave,cfg.cardinalLabelsEnabled);
    cfg.ordinalLabelsEnabled = submittedConfigToggle(req->hasParam("ordinalLabelsEnabled",true),req->hasParam("ordinalLabelsEnabled",true) ? req->getParam("ordinalLabelsEnabled",true)->value().c_str() : "",partialSave,cfg.ordinalLabelsEnabled);
    cfg.rangeRingLabelsEnabled = submittedConfigToggle(req->hasParam("rangeRingLabelsEnabled",true),req->hasParam("rangeRingLabelsEnabled",true) ? req->getParam("rangeRingLabelsEnabled",true)->value().c_str() : "",partialSave,cfg.rangeRingLabelsEnabled);
    cfg.crosshairEnabled = submittedConfigToggle(req->hasParam("crosshairEnabled",true),req->hasParam("crosshairEnabled",true) ? req->getParam("crosshairEnabled",true)->value().c_str() : "",partialSave,cfg.crosshairEnabled);
    cfg.trailsEnabled = submittedConfigToggle(req->hasParam("trailsEnabled",true),req->hasParam("trailsEnabled",true) ? req->getParam("trailsEnabled",true)->value().c_str() : "",partialSave,cfg.trailsEnabled);
    cfg.sweepLineEnabled = submittedConfigToggle(req->hasParam("sweepLineEnabled",true),req->hasParam("sweepLineEnabled",true) ? req->getParam("sweepLineEnabled",true)->value().c_str() : "",partialSave,cfg.sweepLineEnabled);
    cfg.showGroundAircraft = submittedConfigToggle(req->hasParam("showGroundAircraft",true),req->hasParam("showGroundAircraft",true) ? req->getParam("showGroundAircraft",true)->value().c_str() : "",partialSave,cfg.showGroundAircraft);
    cfg.labelDensity = 10;
    if (req->hasParam("uiScale", true)) cfg.uiScale = static_cast<uint8_t>(req->getParam("uiScale", true)->value().toInt());
    if (req->hasParam("aircraftIconScale", true)) cfg.aircraftIconScale = static_cast<uint8_t>(req->getParam("aircraftIconScale", true)->value().toInt());
    if (req->hasParam("aircraftTextScale", true)) cfg.aircraftTextScale = static_cast<uint8_t>(req->getParam("aircraftTextScale", true)->value().toInt());
    if (req->hasParam("aircraftLabelSpacing", true)) cfg.aircraftLabelSpacing = static_cast<uint8_t>(req->getParam("aircraftLabelSpacing", true)->value().toInt());
    if (req->hasParam("fontStyle", true)) cfg.fontStyle = static_cast<uint8_t>(req->getParam("fontStyle", true)->value().toInt());
    if (req->hasParam("displayRotation", true)) cfg.displayRotation = static_cast<uint8_t>(req->getParam("displayRotation", true)->value().toInt()) & 0x03;
    if (req->hasParam("labelBackplateOpacity", true)) cfg.labelBackplateOpacity = static_cast<uint8_t>(req->getParam("labelBackplateOpacity", true)->value().toInt());
    if (req->hasParam("sweepSecondsPerRotation", true)) cfg.sweepSecondsPerRotation = static_cast<uint8_t>(req->getParam("sweepSecondsPerRotation", true)->value().toInt());
    if (req->hasParam("airportIconType", true)) cfg.airportIconType = static_cast<uint8_t>(req->getParam("airportIconType", true)->value().toInt());
    if (req->hasParam("airportLabelScale", true)) cfg.airportLabelScale = static_cast<uint8_t>(req->getParam("airportLabelScale", true)->value().toInt());
    if (req->hasParam("rangeRingStyle", true)) cfg.rangeRingStyle = static_cast<uint8_t>(req->getParam("rangeRingStyle", true)->value().toInt());
    if (req->hasParam("rangeRingThickness", true)) cfg.rangeRingThickness = static_cast<uint8_t>(req->getParam("rangeRingThickness", true)->value().toInt());
    if (req->hasParam("scopeEdgeThickness", true)) cfg.scopeEdgeThickness = static_cast<uint8_t>(req->getParam("scopeEdgeThickness", true)->value().toInt());
    if (req->hasParam("crosshairStyle", true)) cfg.crosshairStyle = static_cast<uint8_t>(req->getParam("crosshairStyle", true)->value().toInt());
    if (req->hasParam("crosshairThickness", true)) cfg.crosshairThickness = static_cast<uint8_t>(req->getParam("crosshairThickness", true)->value().toInt());
    if (req->hasParam("sweepFadeWidthDeg", true)) cfg.sweepFadeWidthDeg = static_cast<uint8_t>(req->getParam("sweepFadeWidthDeg", true)->value().toInt());
    if (req->hasParam("aircraftColor", true)) cfg.aircraftColor = parseColor(req->getParam("aircraftColor", true)->value(), cfg.aircraftColor);
    if (req->hasParam("sweepColor", true)) cfg.sweepColor = parseColor(req->getParam("sweepColor", true)->value(), cfg.sweepColor);
    if (req->hasParam("trailColor", true)) cfg.trailColor = parseColor(req->getParam("trailColor", true)->value(), cfg.trailColor);
    if (req->hasParam("labelColor", true)) cfg.labelColor = parseColor(req->getParam("labelColor", true)->value(), cfg.labelColor);
    if (req->hasParam("detailLabelColor", true)) cfg.detailLabelColor = parseColor(req->getParam("detailLabelColor", true)->value(), cfg.detailLabelColor);
    if (req->hasParam("detailBackgroundColor", true)) cfg.detailBackgroundColor = parseColor(req->getParam("detailBackgroundColor", true)->value(), cfg.detailBackgroundColor);
    if (req->hasParam("altitudeLabelColor", true)) cfg.altitudeLabelColor = parseColor(req->getParam("altitudeLabelColor", true)->value(), cfg.altitudeLabelColor);
    if (req->hasParam("speedLabelColor", true)) cfg.speedLabelColor = parseColor(req->getParam("speedLabelColor", true)->value(), cfg.speedLabelColor);
    if (req->hasParam("landColor", true)) cfg.landColor = parseColor(req->getParam("landColor", true)->value(), cfg.landColor);
    if (req->hasParam("waterColor", true)) cfg.waterColor = parseColor(req->getParam("waterColor", true)->value(), cfg.waterColor);
    if (req->hasParam("roadColor", true)) cfg.roadColor = parseColor(req->getParam("roadColor", true)->value(), cfg.roadColor);
    if (req->hasParam("airportColor", true)) cfg.airportColor = parseColor(req->getParam("airportColor", true)->value(), cfg.airportColor);
    if (req->hasParam("airportLabelColor", true)) cfg.airportLabelColor = parseColor(req->getParam("airportLabelColor", true)->value(), cfg.airportLabelColor);
    if (req->hasParam("scopeBackgroundColor", true)) cfg.scopeBackgroundColor = parseColor(req->getParam("scopeBackgroundColor", true)->value(), cfg.scopeBackgroundColor);
    if (req->hasParam("scopeOutsideColor", true)) cfg.scopeOutsideColor = parseColor(req->getParam("scopeOutsideColor", true)->value(), cfg.scopeOutsideColor);
    if (req->hasParam("mapCoastColor", true)) cfg.mapCoastColor = parseColor(req->getParam("mapCoastColor", true)->value(), cfg.mapCoastColor);
    if (req->hasParam("mapBorderColor", true)) cfg.mapBorderColor = parseColor(req->getParam("mapBorderColor", true)->value(), cfg.mapBorderColor);
    if (req->hasParam("mapWaterLineColor", true)) cfg.mapWaterLineColor = parseColor(req->getParam("mapWaterLineColor", true)->value(), cfg.mapWaterLineColor);
    if (req->hasParam("rangeRingColor", true)) cfg.rangeRingColor = parseColor(req->getParam("rangeRingColor", true)->value(), cfg.rangeRingColor);
    if (req->hasParam("crosshairColor", true)) cfg.crosshairColor = parseColor(req->getParam("crosshairColor", true)->value(), cfg.crosshairColor);
    if (req->hasParam("cardinalLabelColor", true)) cfg.cardinalLabelColor = parseColor(req->getParam("cardinalLabelColor", true)->value(), cfg.cardinalLabelColor);
    if (req->hasParam("ordinalLabelColor", true)) cfg.ordinalLabelColor = parseColor(req->getParam("ordinalLabelColor", true)->value(), cfg.ordinalLabelColor);
    if (req->hasParam("highlightColor", true)) cfg.highlightColor = parseColor(req->getParam("highlightColor", true)->value(), cfg.highlightColor);
    if (req->hasParam("highlightCallsign", true)) cfg.highlightCallsign = normalizeCallsign(req->getParam("highlightCallsign", true)->value());
    if (req->hasParam("followEnabled",true)) cfg.followEnabled=req->getParam("followEnabled",true)->value()=="1";
    if (req->hasParam("followAutoSwitch",true)) cfg.followAutoSwitch=req->getParam("followAutoSwitch",true)->value()=="1";
    if (req->hasParam("followName",true)) cfg.followName=req->getParam("followName",true)->value();
    if (req->hasParam("followFlight",true)) cfg.followFlight=req->getParam("followFlight",true)->value();
    if (req->hasParam("followCallsign",true)) cfg.followCallsign=req->getParam("followCallsign",true)->value();
    if (req->hasParam("followDate",true)) cfg.followDate=req->getParam("followDate",true)->value();
    if (req->hasParam("brightness", true)) cfg.brightness = static_cast<uint8_t>(req->getParam("brightness", true)->value().toInt());
    if (req->hasParam("units", true)) cfg.units = req->getParam("units", true)->value() == "metric" ? Units::Metric : Units::Nautical;
    if (req->hasParam("providerMode", true)) {
      const String provider = req->getParam("providerMode", true)->value();
      cfg.providerMode = provider == "adsb_lol"       ? ProviderMode::AdsbLol
                         : provider == "adsb_fi"        ? ProviderMode::AdsbFi
                         : provider == "airplanes_live" ? ProviderMode::AirplanesLive
                         : provider == "opensky"        ? ProviderMode::OpenSky
                                                        : ProviderMode::Automatic;
    }
    if (req->hasParam("mapStyle", true)) {
      const String style = req->getParam("mapStyle", true)->value();
      cfg.mapStyle = style == "osm_bright_grey" || style == "fr24_dark"
                         ? MapStyle::OSMBrightGrey
                         : style == "osm_bright" || style == "high_contrast" ? MapStyle::OSMBright
                         : style == "positron"                                ? MapStyle::Positron
                                                                              : MapStyle::DarkMatter;
    }
    if (req->hasParam("aircraftLabelMode", true)) {
      const String mode = req->getParam("aircraftLabelMode", true)->value();
      cfg.aircraftLabelMode = mode == "callsign"   ? AircraftLabelMode::CallsignOnly
                              : mode == "full"     ? AircraftLabelMode::Full
                              : mode == "off"      ? AircraftLabelMode::Off
                                                    : AircraftLabelMode::Basic;
    }
    if (!partialSave) cfg.enabledRangesNm = {5, 10, 20, 40, 80, 160, 320};

    if(req->hasParam("locationConfirmed",true)) {
      if(!req->hasParam("lat",true)||!req->hasParam("lon",true)) {
        req->send(400,"application/json","{\"ok\":false,\"error\":\"Confirmez la latitude et la longitude du radar.\"}");return;
      }
      cfg.locationConfigured=true;
    }
    if(req->hasParam("setupCompleted",true)) {
      if(!setupCanFinish(WiFi.status()==WL_CONNECTED && WiFi.SSID()==cfg.wifiSsid,cfg.locationConfigured)) {
        req->send(400,"application/json","{\"ok\":false,\"error\":\"Connectez le Wi-Fi et enregistrez le lieu avant de terminer.\"}");return;
      }
      cfg.setupCompleted=true;
    }
    if(req->hasParam("followEnabled",true) && cfg.followEnabled && cfg.airframesApiKey.isEmpty()) {
      req->send(400,"application/json","{\"ok\":false,\"error\":\"Enregistrez votre clé Airframes avant d’activer un vol.\"}");return;
    }

    String error;
    if (!config_->validate(cfg, &error)) {
      JsonDocument doc;
      doc["ok"] = false;
      doc["error"] = error;
      String out;
      serializeJson(doc, out);
      req->send(400, "application/json", out);
      return;
    }

    const AppConfig oldCfg = config_->get();
    const bool ok = config_->saveAtomic(cfg);
    if (ok) {
      radar_->configure(cfg);
      providers_->configure(cfg.providerMode, cfg.localReceiverUrl);
    }
    req->send(ok ? 200 : 500, "application/json", ok ? "{\"ok\":true,\"rebootRequired\":true}" : "{\"ok\":false,\"error\":\"save failed\"}");
  });

  server_.on("/api/login", HTTP_POST, [this](AsyncWebServerRequest* req) {
    const AppConfig cfg = config_->get();
    if (!cfg.adminPasswordHash.isEmpty()) {
      if (!req->hasParam("password", true) || sha256Hex(req->getParam("password", true)->value()) != cfg.adminPasswordHash) {
        req->send(403, "application/json", "{\"ok\":false}");
        return;
      }
    }
    sessionToken = makeSessionToken();
    AsyncWebServerResponse* res = req->beginResponse(200, "application/json", "{\"ok\":true}");
    res->addHeader("Set-Cookie", "desktop_airspace_session=" + sessionToken + "; Path=/; SameSite=Strict");
    req->send(res);
  });

  server_.on("/api/factory-reset", HTTP_POST, [this](AsyncWebServerRequest* req) {
    if (!requireAuth(req, config_)) return;
    const bool ok = (!remote_||remote_->unpair())&&config_->factoryReset();
    if (ok) {
      radar_->configure(config_->get());
      req->send(200, "application/json", "{\"ok\":true}");
      xTaskCreate(
          [](void*) {
            delay(700);
            ESP.restart();
          },
          "factory_reset", 2048, nullptr, 1, nullptr);
    } else {
      req->send(500, "application/json", "{\"ok\":false}");
    }
  });

  server_.on("/api/reboot", HTTP_POST, [this](AsyncWebServerRequest* req) {
    if (!requireAuth(req, config_)) return;
    req->send(200, "application/json", "{\"ok\":true}");
    xTaskCreate(
        [](void*) {
          delay(500);
          ESP.restart();
        },
        "reboot", 2048, nullptr, 1, nullptr);
  });

  // Use the radar origin so relative API calls still work after a captive probe.
  auto portal = [](AsyncWebServerRequest* req) {
    const IPAddress ip = WiFi.softAPIP();
    const bool hotspot = (WiFi.getMode() & WIFI_AP) && req->client()->localIP() == ip;
    const String address = ip.toString();
    if (hotspot && (req->url() != "/" || (req->host() != address && req->host() != address + ":80"))) {
      auto* response = req->beginResponse(302);
      response->addHeader("Location", "http://" + address + "/");
      response->addHeader("Cache-Control", "no-store");
      req->send(response);
      return;
    }
    if (req->url() != "/") {
      req->redirect("/");
      return;
    }
    auto* res = req->beginResponse(200, "text/html; charset=utf-8", kEmbeddedPanel, sizeof(kEmbeddedPanel));
    res->addHeader("Content-Encoding", "gzip");
    res->addHeader("Cache-Control", "no-store");
    req->send(res);
  };
  for (const char* path : {"/", "/generate_204", "/fwlink", "/hotspot-detect.html", "/library/test/success.html", "/gen_204", "/connecttest.txt"})
    server_.on(path, HTTP_GET, portal);

  server_.on("/favicon.ico", HTTP_GET, [](AsyncWebServerRequest* req) {
    req->send(204);
  });

  server_.serveStatic("/", LittleFS, "/www/").setDefaultFile("index.html");
  server_.onNotFound([portal](AsyncWebServerRequest* req) {
    if (req->method() == HTTP_GET) {
      portal(req);
    } else {
      req->send(404, "application/json", "{\"error\":\"not found\"}");
    }
  });
  server_.begin();
}

}  // namespace micro_radar
