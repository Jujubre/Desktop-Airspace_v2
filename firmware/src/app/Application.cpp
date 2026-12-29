#include "app/Application.h"
#include "display/SpotpearSmokeDisplay.h"
#include "network/TlsMemory.h"
#include "network/CooperativeTlsClient.h"

#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include <math.h>

namespace micro_radar {
namespace {
constexpr uint32_t kProviderMinFreeHeap = 46000;
constexpr uint32_t kProviderLowHeapBackoffMs = 9000;

String urlEncode(const String& value) {
  String encoded;
  const char* hex = "0123456789ABCDEF";
  for (size_t i = 0; i < value.length(); ++i) {
    const uint8_t c = static_cast<uint8_t>(value[i]);
    if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.') {
      encoded += static_cast<char>(c);
    } else {
      encoded += '%';
      encoded += hex[c >> 4];
      encoded += hex[c & 0x0F];
    }
  }
  return encoded;
}

RouteLookupCache routeCache;

struct AircraftMetaCacheEntry {
  String icao24;
  String registration;
  String typeCode;
  String modelName;
  String operatorName;
  uint32_t updatedMs {0};
  bool valid {false};
};

AircraftMetaCacheEntry aircraftMetaCache[24];
uint8_t aircraftMetaCacheCursor = 0;

bool hasRouteDetails(const Aircraft& aircraft) {
  return aircraft.routeOrigin.available() && !aircraft.routeOrigin.value.isEmpty() &&
         aircraft.routeDestination.available() && !aircraft.routeDestination.value.isEmpty();
}

bool hasAircraftMetadata(const Aircraft& aircraft) {
  return aircraft.typeCode.available() && aircraft.modelName.available();
}

bool tlsHeadroomOk(bool selectedPriority) {
  return network::tlsHeadroom(selectedPriority);
}

String compactIcao(String icao24) {
  icao24.trim();
  icao24.toUpperCase();
  return icao24;
}

void applyRouteRecord(const RouteLookupRecord& record,const Aircraft& source,Aircraft* enrichment) {
  enrichment->icao24=source.icao24;
  enrichment->callsign=source.callsign;
  enrichment->routeLookupState=record.state;
  enrichment->routeLookupChangedMs=record.updatedMs;
  if (record.airline[0]) enrichment->airlineName={String(record.airline),FieldState::ProviderSupplied};
  if (record.origin[0]) enrichment->routeOrigin={String(record.origin),FieldState::ProviderSupplied};
  if (record.destination[0]) enrichment->routeDestination={String(record.destination),FieldState::ProviderSupplied};
}

bool aircraftMetaCacheLookup(const String& key, Aircraft* enrichment) {
  if (!enrichment || key.isEmpty()) return false;
  for (AircraftMetaCacheEntry& entry : aircraftMetaCache) {
    if (!entry.valid || entry.icao24 != key) continue;
    enrichment->icao24 = key;
    if (!entry.registration.isEmpty()) enrichment->registration = {entry.registration, FieldState::ProviderSupplied};
    if (!entry.typeCode.isEmpty()) enrichment->typeCode = {entry.typeCode, FieldState::ProviderSupplied};
    if (!entry.modelName.isEmpty()) enrichment->modelName = {entry.modelName, FieldState::ProviderSupplied};
    if (!entry.operatorName.isEmpty()) enrichment->operatorName = {entry.operatorName, FieldState::ProviderSupplied};
    return true;
  }
  return false;
}

void aircraftMetaCacheStore(const String& key, const Aircraft& enrichment) {
  if (key.isEmpty()) return;
  AircraftMetaCacheEntry* slot = nullptr;
  for (AircraftMetaCacheEntry& entry : aircraftMetaCache) {
    if (entry.valid && entry.icao24 == key) {
      slot = &entry;
      break;
    }
  }
  if (!slot) slot = &aircraftMetaCache[aircraftMetaCacheCursor++ % (sizeof(aircraftMetaCache) / sizeof(aircraftMetaCache[0]))];
  slot->icao24 = key;
  slot->registration = enrichment.registration.available() ? enrichment.registration.value : "";
  slot->typeCode = enrichment.typeCode.available() ? enrichment.typeCode.value : "";
  slot->modelName = enrichment.modelName.available() ? enrichment.modelName.value : "";
  slot->operatorName = enrichment.operatorName.available() ? enrichment.operatorName.value : "";
  slot->updatedMs = millis();
  slot->valid = true;
}

bool fetchAircraftMetadata(const Aircraft& source, Aircraft* enrichment, uint16_t timeoutMs = 1000) {
  if (!enrichment || source.icao24.isEmpty()) return false;
  const String icao24 = compactIcao(source.icao24);
  if (icao24.length() < 4) return false;

  network::CooperativeTlsClient* client = new network::CooperativeTlsClient();
  HTTPClient* http = new HTTPClient();
  if (!client || !http) {
    delete client;
    delete http;
    return false;
  }
  client->setInsecure();
  client->setHandshakeTimeout(3);
  client->setTimeout(2);
  http->setConnectTimeout(1800);
  http->setTimeout(timeoutMs);
  http->setReuse(false);
  http->useHTTP10(true);
  http->setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  const String url = "https://api.adsbdb.com/v0/aircraft/" + icao24;
  if (!http->begin(*client, url)) {
    delete http;
    delete client;
    return false;
  }
  const int code = http->GET();
  if (code != 200) {
    Serial.printf("Aircraft meta HTTP %d: %s\n", code, icao24.c_str());
    http->end();
    delete http;
    delete client;
    return false;
  }
  Stream& stream = http->getStream();
  JsonDocument doc;
  const DeserializationError err = deserializeJson(doc, stream);
  http->end();
  delete http;
  delete client;

  if (err != DeserializationError::Ok) {
    Serial.printf("Aircraft meta JSON failed: %s\n", icao24.c_str());
    return false;
  }
  JsonObject aircraft = doc["response"]["aircraft"].as<JsonObject>();
  if (aircraft.isNull()) {
    Serial.printf("Aircraft meta empty: %s\n", icao24.c_str());
    return false;
  }
  const String typeCode = aircraft["icao_type"] | "";
  const String type = aircraft["type"] | "";
  const String manufacturer = aircraft["manufacturer"] | "";
  const String registration = aircraft["registration"] | "";
  const String owner = aircraft["registered_owner"] | "";
  String model = type;
  if (!manufacturer.isEmpty() && model.indexOf(manufacturer) < 0) model = manufacturer + " " + model;
  model.trim();

  if (typeCode.isEmpty() && model.isEmpty() && registration.isEmpty() && owner.isEmpty()) {
    Serial.printf("Aircraft meta no useful fields: %s\n", icao24.c_str());
    return false;
  }
  enrichment->icao24 = source.icao24;
  if (!registration.isEmpty()) enrichment->registration = {registration, FieldState::ProviderSupplied};
  if (!typeCode.isEmpty()) enrichment->typeCode = {typeCode, FieldState::ProviderSupplied};
  if (!model.isEmpty()) enrichment->modelName = {model, FieldState::ProviderSupplied};
  if (!owner.isEmpty()) enrichment->operatorName = {owner, FieldState::ProviderSupplied};
  Serial.printf("Aircraft meta ok: %s type=%s model=%s\n", icao24.c_str(), typeCode.c_str(), model.c_str());
  return true;
}

const char* wifiStatusName(wl_status_t status) {
  switch (status) {
    case WL_CONNECTED: return "connected";
    case WL_NO_SSID_AVAIL: return "ssid-not-found";
    case WL_CONNECT_FAILED: return "connect-failed";
    case WL_CONNECTION_LOST: return "connection-lost";
    case WL_DISCONNECTED: return "disconnected";
    case WL_IDLE_STATUS: return "idle";
    default: return "unknown";
  }
}

RouteLookupRecord fetchRouteEnrichment(const Aircraft& source,uint16_t timeoutMs=1800) {
  RouteLookupRecord result;
  result.state=RouteLookupState::RetryLater;
  if (!source.callsign.available() || !routeLookupKey(source.callsign.value.c_str(),result.callsign,sizeof(result.callsign))) {
    result.state=RouteLookupState::NotFound;
    return result;
  }
  network::CooperativeTlsClient client;
  HTTPClient http;
  client.setInsecure();
  client.setHandshakeTimeout(3);
  client.setTimeout(2);
  http.setConnectTimeout(1800);
  http.setTimeout(timeoutMs);
  http.setReuse(false);
  http.useHTTP10(true);
  const String url="https://api.adsbdb.com/v0/callsign/"+urlEncode(String(result.callsign));
  if (!http.begin(client,url)) return result;
  const int code=http.GET();
  if (code!=200) {
    if (code==404 || code==400) result.state=RouteLookupState::NotFound;
    Serial.printf("Route lookup HTTP %d: %s\n",code,result.callsign);
    http.end();
    return result;
  }
  Stream& stream=http.getStream();
  stream.setTimeout(timeoutMs);
  JsonDocument filter;
  auto fields=filter["response"]["flightroute"];
  fields["airline"]["name"]=true;
  fields["origin"]["icao_code"]=true; fields["origin"]["iata_code"]=true;
  fields["destination"]["icao_code"]=true; fields["destination"]["iata_code"]=true;
  JsonDocument doc;
  const auto error=deserializeJson(doc,stream,DeserializationOption::Filter(filter));
  http.end();
  if (error) {
    Serial.printf("Route lookup JSON failed: %s\n",result.callsign);
    return result;
  }
  JsonObjectConst route=doc["response"]["flightroute"].as<JsonObjectConst>();
  result.state=RouteLookupState::NotFound;
  if (route.isNull()) return result;
  const char* airline=route["airline"]["name"] | "";
  const char* origin=route["origin"]["icao_code"] | "";
  const char* destination=route["destination"]["icao_code"] | "";
  if (!origin[0]) origin=route["origin"]["iata_code"] | "";
  if (!destination[0]) destination=route["destination"]["iata_code"] | "";
  snprintf(result.airline,sizeof(result.airline),"%s",airline);
  snprintf(result.origin,sizeof(result.origin),"%s",origin);
  snprintf(result.destination,sizeof(result.destination),"%s",destination);
  if (result.origin[0] && result.destination[0]) result.state=RouteLookupState::Ready;
  return result;
}

}  // namespace

void Application::begin() {
  network::configureTlsMemory();
  networkMutex_ = xSemaphoreCreateMutex();
  Serial.println("Application.begin: config");
  config_.begin();
  microRadarSmokeLoadAtlas(); // Early display bring-up precedes the LittleFS mount.
  const AppConfig cfg = config_.get();

  Serial.println("Application.begin: wifi");
  wifi_.begin(cfg.wifiSsid, cfg.wifiPassword, cfg.setupCompleted);
  configTime(0,0,"pool.ntp.org","time.google.com");

  Serial.println("Application.begin: radar");
  radar_.configure(cfg);
  Serial.println("Application.begin: maps");
  maps_.begin();
  Serial.println("Application.begin: providers");
  providers_.begin();
  providers_.setInteractivePending(&routeLookupWaiting_);
  providers_.configure(cfg.providerMode, cfg.localReceiverUrl);
  Serial.println("Application.begin: ui");
  weather_.begin();
  briefing_.begin();
  flight_.begin(&config_);
  remote_.begin(&config_);
  ui_.begin(&radar_, &config_, &maps_, &wifi_, &weather_, &briefing_, &flight_, &remote_);
  Serial.println("Application.begin: web");
  web_.begin(&config_, &radar_, &maps_, &providers_, &briefing_, &flight_, &remote_);

  Serial.println("Application.begin: provider task");
  xTaskCreatePinnedToCore(providerTaskEntry, "provider", 7168, this, 1, &providerTaskHandle_, 0);
  Serial.println("Application.begin: map task");
  xTaskCreatePinnedToCore(mapTaskEntry, "map", 12288, this, 0, &mapTaskHandle_, 1);
  Serial.println("Application.begin: enrichment task");
  xTaskCreatePinnedToCore(enrichmentTaskEntry, "enrich", 10240, this, 1, &enrichmentTaskHandle_, 0);
  xTaskCreatePinnedToCore(weatherTaskEntry, "weather", 10240, this, 0, &weatherTaskHandle_, 0);
  xTaskCreatePinnedToCore(flightTaskEntry, "flight", 12288, this, 0, nullptr, 0);
}

void Application::flightTaskEntry(void* arg) { static_cast<Application*>(arg)->flightTask(); }

void Application::flightTask() {
  while (true) {
    const bool flightDue=flight_.due(millis()),remoteDue=remote_.due(millis());
    if ((flightDue||remoteDue) && WiFi.status()==WL_CONNECTED &&
        !routeLookupWaiting_.load(std::memory_order_relaxed) && tlsHeadroomOk(true)) {
      if (!networkMutex_ || xSemaphoreTake(networkMutex_,pdMS_TO_TICKS(500))==pdTRUE) {
        if(remoteDue)remote_.refresh();
        else flight_.refresh();
        if (networkMutex_) xSemaphoreGive(networkMutex_);
      }
    }
    vTaskDelay(pdMS_TO_TICKS(1000));
  }
}

void Application::loop() {
  const uint32_t now = millis();
  if (now - lastWifiConfigCheckMs_ >= 1000) {
    lastWifiConfigCheckMs_ = now;
    const AppConfig cfg = config_.get();
    wifi_.updateCredentials(cfg.wifiSsid, cfg.wifiPassword, cfg.setupCompleted);
  }
  wifi_.tick(millis());
  if (wifi_.takeMenuRequest()) ui_.openSetup();
  ui_.tick();
  // Block for one tick so the lower-priority map task can also progress.
  vTaskDelay(1);
}

void Application::providerTaskEntry(void* arg) {
  static_cast<Application*>(arg)->providerTask();
}

void Application::mapTaskEntry(void* arg) {
  static_cast<Application*>(arg)->mapTask();
}

void Application::enrichmentTaskEntry(void* arg) {
  static_cast<Application*>(arg)->enrichmentTask();
}

void Application::weatherTaskEntry(void* arg) {
  static_cast<Application*>(arg)->weatherTask();
}

void Application::weatherTask() {
  // Let the initial aircraft and map requests start first.
  vTaskDelay(pdMS_TO_TICKS(15000));
  while (true) {
    const AppConfig cfg = config_.get();
    if (!routeLookupWaiting_.load(std::memory_order_relaxed) &&
        weather_.due(cfg.homeLat, cfg.homeLon, millis()) && WiFi.status() == WL_CONNECTED &&
        tlsHeadroomOk(false)) {
      if (!networkMutex_ || xSemaphoreTake(networkMutex_, pdMS_TO_TICKS(500)) == pdTRUE) {
        weather_.refresh(cfg.homeLat, cfg.homeLon);
        if (networkMutex_) xSemaphoreGive(networkMutex_);
      }
    }
    if (!routeLookupWaiting_.load(std::memory_order_relaxed) && WiFi.status() == WL_CONNECTED &&
        tlsHeadroomOk(false) &&
        briefing_.due(cfg.homeLat, cfg.homeLon, millis())) {
      if (!networkMutex_ || xSemaphoreTake(networkMutex_, pdMS_TO_TICKS(500)) == pdTRUE) {
        briefing_.refresh(cfg.homeLat, cfg.homeLon);
        if (networkMutex_) xSemaphoreGive(networkMutex_);
      }
    }
    vTaskDelay(pdMS_TO_TICKS(1000));
  }
}

void Application::mapTask() {
  uint32_t lastAttemptMs = 0;
  uint32_t lastAirportAttemptMs = 0;
  uint32_t lastWifiWaitLogMs = 0;
  double lastLat = 999.0;
  double lastLon = 999.0;
  uint16_t lastRange = 0;
  double lastAirportLat = 999.0;
  double lastAirportLon = 999.0;
  uint16_t lastAirportRange = 0;
  while (true) {
    if (routeLookupWaiting_.load(std::memory_order_relaxed)) {
      vTaskDelay(pdMS_TO_TICKS(150));
      continue;
    }
    const AppConfig cfg = config_.get();
    const bool scopeChanged = fabs(cfg.homeLat - lastLat) > 0.000001 || fabs(cfg.homeLon - lastLon) > 0.000001 || cfg.rangeNm != lastRange;
    const uint32_t retryDelayMs = scopeChanged ? 0 : 10000;
    const bool currentMap = maps_.isCurrentForLocation(cfg.homeLat, cfg.homeLon, cfg.rangeNm, cfg.mapStyle);
    const bool needsMap = !maps_.hasActivePackage() || !currentMap;
    const bool airportScopeChanged = fabs(cfg.homeLat - lastAirportLat) > 0.000001 || fabs(cfg.homeLon - lastAirportLon) > 0.000001 ||
                                     cfg.rangeNm != lastAirportRange;
    const bool needsAirportPoints = cfg.mapEnabled && cfg.airportsEnabled && currentMap && maps_.pointCount() == 0 && !cfg.geoapifyApiKey.isEmpty() &&
                                    (airportScopeChanged || millis() - lastAirportAttemptMs >= 60000);
    if (cfg.mapEnabled && needsMap && millis() - lastAttemptMs >= retryDelayMs) {
      maps_.setRefreshing(true);
      if (WiFi.status() != WL_CONNECTED) {
        if (millis() - lastWifiWaitLogMs >= 5000) {
          lastWifiWaitLogMs = millis();
          Serial.printf("Map task: waiting for Wi-Fi before map refresh status=%s(%d)\n", wifiStatusName(WiFi.status()),
                        static_cast<int>(WiFi.status()));
        }
        vTaskDelay(pdMS_TO_TICKS(500));
        continue;
      }
      Serial.printf("Map task: refreshing static map active=%d current=%d\n", maps_.hasActivePackage(), currentMap);
      if (networkMutex_ && xSemaphoreTake(networkMutex_, pdMS_TO_TICKS(1500)) != pdTRUE) {
        Serial.println("Map task: network busy, retry later");
        vTaskDelay(pdMS_TO_TICKS(500));
        continue;
      }
      // Network contention is not a failed download: start backoff only once
      // the request can actually run, rather than delaying the first map by 10s.
      lastAttemptMs = millis();
      lastLat = cfg.homeLat;
      lastLon = cfg.homeLon;
      lastRange = cfg.rangeNm;
      maps_.retryDownloadForLocation(cfg.homeLat, cfg.homeLon, cfg.rangeNm, cfg.geoapifyApiKey, cfg.mapStyle);
      if (networkMutex_) xSemaphoreGive(networkMutex_);
      maps_.setRefreshing(false);
      Serial.println("Map task: " + maps_.statusText());
    } else if (needsAirportPoints) {
      maps_.setRefreshing(true);
      if (WiFi.status() != WL_CONNECTED) {
        if (millis() - lastWifiWaitLogMs >= 5000) {
          lastWifiWaitLogMs = millis();
          Serial.printf("Map task: waiting for Wi-Fi before airport refresh status=%s(%d)\n", wifiStatusName(WiFi.status()),
                        static_cast<int>(WiFi.status()));
        }
        vTaskDelay(pdMS_TO_TICKS(500));
        continue;
      }
      lastAirportLat = cfg.homeLat;
      lastAirportLon = cfg.homeLon;
      lastAirportRange = cfg.rangeNm;
      Serial.println("Map task: refreshing airport points for current map");
      if (networkMutex_ && xSemaphoreTake(networkMutex_, pdMS_TO_TICKS(1500)) != pdTRUE) {
        Serial.println("Map task: network busy, airport retry later");
        vTaskDelay(pdMS_TO_TICKS(500));
        continue;
      }
      lastAirportAttemptMs = millis();
      maps_.refreshAirportPointsForLocation(cfg.homeLat, cfg.homeLon, cfg.rangeNm, cfg.geoapifyApiKey);
      if (networkMutex_) xSemaphoreGive(networkMutex_);
      maps_.setRefreshing(false);
      Serial.println("Map task: airport points=" + String(maps_.pointCount()));
    } else {
      maps_.setRefreshing(false);
    }
    vTaskDelay(pdMS_TO_TICKS(500));
  }
}

void Application::providerTask() {
  uint32_t lastWifiLogMs = 0;
  while (true) {
    if (WiFi.status() != WL_CONNECTED) {
      const uint32_t now = millis();
      const AppConfig cfg = config_.get();
      if (now - lastWifiLogMs >= 5000) {
        lastWifiLogMs = now;
        Serial.printf("Wi-Fi wait: status=%s(%d) ssid=%s rssi=%d\n", wifiStatusName(WiFi.status()), static_cast<int>(WiFi.status()),
                      cfg.wifiSsid.isEmpty() ? "<none>" : cfg.wifiSsid.c_str(), WiFi.RSSI());
      }
      vTaskDelay(pdMS_TO_TICKS(500));
      continue;
    }
    lastWifiLogMs = millis();
    std::vector<Aircraft> aircraft;
    AppConfig cfg = config_.get();
    providers_.configure(cfg.providerMode, cfg.localReceiverUrl);
    const uint16_t rangeNm = radar_.rangeNm();
    const uint32_t pollStartMs = millis();
    const uint32_t freeHeap = ESP.getFreeHeap();
    Serial.printf("Provider poll: %.6f, %.6f, %u NM heap=%u max=%u\n", cfg.homeLat, cfg.homeLon, rangeNm, static_cast<unsigned>(freeHeap),
                  static_cast<unsigned>(ESP.getMaxAllocHeap()));
    if (freeHeap < (network::tlsUsesExternalMemory() ? 26000U : kProviderMinFreeHeap)) {
      Serial.printf("Provider poll skipped: low heap keeps web alive free=%u\n", static_cast<unsigned>(freeHeap));
      vTaskDelay(pdMS_TO_TICKS(kProviderLowHeapBackoffMs));
      continue;
    }
    if (networkMutex_ && xSemaphoreTake(networkMutex_, pdMS_TO_TICKS(2500)) != pdTRUE) {
      Serial.println("Provider poll skipped: network busy");
      vTaskDelay(pdMS_TO_TICKS(1200));
      continue;
    }
    const bool providerOk = providers_.fetch({cfg.homeLat, cfg.homeLon}, rangeNm, &aircraft);
    if (networkMutex_) xSemaphoreGive(networkMutex_);
    if (providerOk) {
      const size_t providerCount = aircraft.size();
      if (providerCount == 0 && radar_.visibleAircraftCount() > 0) {
        Serial.println("Provider poll empty; keeping recent radar state");
        vTaskDelay(pdMS_TO_TICKS(2500));
        continue;
      }
      radar_.ingest(std::move(aircraft));
      const ProviderStatus status = providers_.status();
      Serial.printf("Provider poll ok: provider=%u visible=%u groundHidden=%s range=%u ms=%u heap=%u max=%u status=%s\n", static_cast<unsigned>(providerCount),
                    static_cast<unsigned>(radar_.visibleAircraftCount()), cfg.showGroundAircraft ? "off" : "on", rangeNm,
                    static_cast<unsigned>(millis() - pollStartMs), static_cast<unsigned>(ESP.getFreeHeap()), static_cast<unsigned>(ESP.getMaxAllocHeap()),
                    status.message.c_str());
      ui_.invalidate();
      if (enrichmentTaskHandle_) xTaskNotifyGive(enrichmentTaskHandle_);
    } else {
      Serial.printf("Provider poll failed: ms=%u status=%s\n", static_cast<unsigned>(millis() - pollStartMs), providers_.status().message.c_str());
    }
    vTaskDelay(pdMS_TO_TICKS(5000));
  }
}

void Application::enrichmentTask() {
  String lastMetaKey;
  uint32_t lastMetaAttemptMs=0;
  while (true) {
    if (WiFi.status()!=WL_CONNECTED) {
      routeLookupWaiting_.store(false,std::memory_order_relaxed);
      ulTaskNotifyTake(pdTRUE,pdMS_TO_TICKS(500));
      continue;
    }
    Aircraft selectedAircraft;
    if (!radar_.snapshotSelectedAircraft(&selectedAircraft)) {
      routeLookupWaiting_.store(false,std::memory_order_relaxed);
      ulTaskNotifyTake(pdTRUE,pdMS_TO_TICKS(250));
      continue;
    }
    const Aircraft* candidate=&selectedAircraft;
    const uint32_t now=millis();
    char key[17] {};
    const bool validCallsign=candidate->callsign.available() &&
      routeLookupKey(candidate->callsign.value.c_str(),key,sizeof(key));
    bool needsRoute=validCallsign && !hasRouteDetails(*candidate);
    Aircraft enrichment;
    if (validCallsign) {
      if (const auto cached=routeCache.lookup(key,now)) {
        if (candidate->routeLookupState!=cached->state || candidate->routeLookupChangedMs!=cached->updatedMs) {
          applyRouteRecord(*cached,*candidate,&enrichment);
          radar_.mergeEnrichment(enrichment);
        }
        needsRoute=false;
      } else if (!needsRoute && candidate->routeLookupState!=RouteLookupState::Ready) {
        enrichment.icao24=candidate->icao24;
        enrichment.callsign=candidate->callsign;
        enrichment.routeLookupState=RouteLookupState::Ready;
        enrichment.routeLookupChangedMs=now;
        radar_.mergeEnrichment(enrichment);
      }
    }
    if (needsRoute) {
      enrichment=Aircraft{};
      enrichment.icao24=candidate->icao24;
      enrichment.callsign=candidate->callsign;
      if (candidate->routeLookupState!=RouteLookupState::Queued) {
        enrichment.routeLookupState=RouteLookupState::Queued;
        enrichment.routeLookupChangedMs=now;
        radar_.mergeEnrichment(enrichment);
      }
      routeLookupWaiting_.store(true,std::memory_order_relaxed);
      if (networkMutex_ && xSemaphoreTake(networkMutex_,pdMS_TO_TICKS(350))!=pdTRUE) {
        ulTaskNotifyTake(pdTRUE,pdMS_TO_TICKS(80));
        continue;
      }
      // Selection may have changed while the shared connection was busy.
      Aircraft current;
      const bool stillSelected=radar_.snapshotSelectedAircraft(&current) &&
        current.icao24==candidate->icao24 && current.callsign.available() &&
        sameRouteCallsign(current.callsign.value.c_str(),key);
      if (!stillSelected) {
        if (networkMutex_) xSemaphoreGive(networkMutex_);
        routeLookupWaiting_.store(false,std::memory_order_relaxed);
        continue;
      }
      // Memory used by the previous TLS request must be released before we
      // decide whether this lookup can run; checking before the mutex can starve it.
      if (!tlsHeadroomOk(true)) {
        if (networkMutex_) xSemaphoreGive(networkMutex_);
        routeLookupWaiting_.store(false,std::memory_order_relaxed);
        RouteLookupRecord record;
        snprintf(record.callsign,sizeof(record.callsign),"%s",key);
        record.state=RouteLookupState::RetryLater;
        record.updatedMs=millis();
        routeCache.store(record,record.updatedMs);
        applyRouteRecord(record,*candidate,&enrichment);
        radar_.mergeEnrichment(enrichment);
        Serial.printf("Route lookup deferred: low heap free=%u max=%u\n",ESP.getFreeHeap(),ESP.getMaxAllocHeap());
        ulTaskNotifyTake(pdTRUE,pdMS_TO_TICKS(150));
        continue;
      }
      const uint32_t start=millis();
      enrichment.routeLookupState=RouteLookupState::Loading;
      enrichment.routeLookupChangedMs=start;
      radar_.mergeEnrichment(enrichment);
      auto record=fetchRouteEnrichment(*candidate,1800);
      record.updatedMs=millis();
      if (networkMutex_) xSemaphoreGive(networkMutex_);
      routeLookupWaiting_.store(false,std::memory_order_relaxed);
      routeCache.store(record,record.updatedMs);
      enrichment=Aircraft{};
      applyRouteRecord(record,*candidate,&enrichment);
      radar_.mergeEnrichment(enrichment);
      Serial.printf("Route lookup complete: %s state=%u ms=%lu\n",key,static_cast<unsigned>(record.state),
                    static_cast<unsigned long>(millis()-start));
      ulTaskNotifyTake(pdTRUE,pdMS_TO_TICKS(100));
      continue;
    }
    routeLookupWaiting_.store(false,std::memory_order_relaxed);
    // Route success or an explicit failure never prevents aircraft metadata.
    const String metaKey=compactIcao(candidate->icao24);
    if (!hasAircraftMetadata(*candidate) && metaKey.length()>=4) {
      Aircraft metadata;
      if (aircraftMetaCacheLookup(metaKey,&metadata)) {
        radar_.mergeEnrichment(metadata);
      } else if (metaKey!=lastMetaKey || now-lastMetaAttemptMs>=60000) {
        if (tlsHeadroomOk(true) && (!networkMutex_ || xSemaphoreTake(networkMutex_,pdMS_TO_TICKS(150))==pdTRUE)) {
          lastMetaKey=metaKey;
          lastMetaAttemptMs=millis();
          if (tlsHeadroomOk(true) && fetchAircraftMetadata(*candidate,&metadata,1000)) {
            aircraftMetaCacheStore(metaKey,metadata);
            radar_.mergeEnrichment(metadata);
          }
          if (networkMutex_) xSemaphoreGive(networkMutex_);
        }
      }
    }
    ulTaskNotifyTake(pdTRUE,pdMS_TO_TICKS(200));
  }
}

}  // namespace micro_radar
