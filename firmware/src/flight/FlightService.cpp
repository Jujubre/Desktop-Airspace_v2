#include "flight/FlightService.h"
#include "flight/FlightConfig.h"
#include "flight/FlightDecode.h"
#include "flight/AirframesAuth.h"
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <stdlib.h>
#include <esp_heap_caps.h>
#include "network/CooperativeTlsClient.h"
#include "network/CooperativeJsonReader.h"

extern const uint8_t flightRootBundleStart[] asm("_binary_x509_crt_bundle_start");
extern const uint8_t flightRootBundleEnd[] asm("_binary_x509_crt_bundle_end");

namespace micro_radar {
namespace {
class FlightBody : public Stream {
 public:
  const size_t capacity;
  uint8_t* bytes;
  size_t length=0;
  explicit FlightBody(size_t maximum=131072):capacity(maximum),bytes(static_cast<uint8_t*>(heap_caps_malloc(maximum+1,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT))) {}
  ~FlightBody() override { heap_caps_free(bytes); }
  size_t write(uint8_t value) override { return write(&value,1); }
  size_t write(const uint8_t* data,size_t size) override {
    if (!bytes || size>capacity-length) return 0;
    memcpy(bytes+length,data,size); length+=size; bytes[length]=0; return size;
  }
  int available() override { return 0; }
  int read() override { return -1; }
  int peek() override { return -1; }
  void flush() override {}
};
int fetchJson(const String& url,JsonDocument& doc,uint32_t& retryAfter,const String& requestBody=String(),bool arrivalDetails=false,const String& apiKey=String()) {
  network::CooperativeTlsClient client;
  HTTPClient http;
  client.setCACertBundle(flightRootBundleStart,flightRootBundleEnd-flightRootBundleStart);
  client.setHandshakeTimeout(5);
  http.setConnectTimeout(3000);
  http.setTimeout(requestBody.length() || arrivalDetails ? 12000 : 5000);
  http.setReuse(false);
  http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
  http.useHTTP10(false);
  http.setUserAgent("DesktopAirspace/flight-prototype (github.com/Jujubre/Desktop-Airspace_v2)");
  const char* headers[]={"Retry-After","RateLimit"};
  http.collectHeaders(headers,2);
  if (!http.begin(client,url)) return -1;
  // Never attach the Airframes credential to the independent route provider.
  if (!flight::authenticateAirframesRequest(http,url.c_str(),apiKey.c_str())) { http.end(); return -3; }
  if (requestBody.length()) http.addHeader("Content-Type","application/json");
  const int code=requestBody.length() ? http.POST(requestBody) : http.GET();
  if (code==429 || code==503) {
    const String value=http.header("Retry-After");
    char* end=nullptr;
    const unsigned long seconds=strtoul(value.c_str(),&end,10);
    // HTTP-date or absent Retry-After: conservatively pause for 15 minutes.
    retryAfter=end!=value.c_str() && *end==0 ? (seconds>86400 ? 86400 : seconds) : 900;
  }
  // Honour an exhausted minute/hour/day window even on a successful response.
  const String limits=http.header("RateLimit");
  int offset=0;
  while (offset<static_cast<int>(limits.length())) {
    const int comma=limits.indexOf(',',offset);
    const String window=limits.substring(offset,comma<0 ? limits.length() : comma);
    const int available=window.indexOf("a="),wait=window.indexOf("w=");
    if (available>=0 && wait>=0 && window.substring(available+2).toInt()==0) {
      const uint32_t seconds=static_cast<uint32_t>(window.substring(wait+2).toInt());
      if (seconds>retryAfter) retryAfter=seconds>86400 ? 86400 : seconds;
    }
    if (comma<0) break;
    offset=comma+1;
  }
  int result=code;
  if (code==200) {
    // Fixed endpoint + exact callsign keeps normal responses very small.
    // Reject unexpectedly large responses before allocating the JSON tree.
    // Flight detail includes bounded recent messages/events even though we only
    // retain its small arrival record. AF174's public detail exceeds 128 KiB.
    FlightBody body(arrivalDetails?524288:131072);
    if (!body.bytes || http.getSize()>static_cast<int>(body.capacity) || http.writeToStream(&body)<0) result=-2;
    else {
      network::CooperativeJsonReader reader(reinterpret_cast<const char*>(body.bytes),body.length,[](){vTaskDelay(1);});
      if (arrivalDetails) {
        JsonDocument filter;
        for(const char* key:{"id","flight","flightIata","flightIcao","phase","phaseAt","phaseSource","departureTimeScheduled","departureTimeActual","arrivalTimeScheduled","arrivalTimeEstimated","arrivalTimeActual"})filter[key]=true;
        filter["airframe"]["icao"]=true;
        if (deserializeJson(doc,reader,DeserializationOption::Filter(filter))) result=-2;
      } else if (url.startsWith("https://api.adsb.lol/") || url.startsWith("https://opendata.adsb.fi/")) {
        JsonDocument filter;
        filter["now"]=true;
        for (const char* key: {"flight","hex","lat","lon","seen_pos","alt_baro","gs","track","baro_rate"})
          filter["ac"][0][key]=true;
        if (deserializeJson(doc,reader,DeserializationOption::Filter(filter))) result=-2;
      } else if (requestBody.length()) {
        // Public messages include station/user metadata that the tracker never
        // needs. Keep only identity and fields carried by individual reports.
        JsonDocument filter;
        auto row=filter["messages"][0];
        for (const char* key: {"timestamp","latitude","longitude","altitude","sourceType","flightNumber"}) row[key]=true;
        for (const char* key: {"icao"}) row["airframe"][key]=true;
        for (const char* key: {"id","flight","flightIata","flightIcao","departureTimeScheduled","departureTimeActual","arrivalTimeScheduled","arrivalTimeEstimated","arrivalTimeActual","phase","phaseAt","phaseSource"}) row["flight"][key]=true;
        if (deserializeJson(doc,reader,DeserializationOption::Filter(filter))) result=-2;
      } else if (deserializeJson(doc,reader)) result=-2;
    }
  }
  http.end();
  return result;
}
}
void FlightService::begin(ConfigManager* config) {
  config_=config;
  mutex_=xSemaphoreCreateMutex();
  budgetStoreReady_=budgetStore_.begin("follow_ocean",false);
  if (budgetStoreReady_) {
    airframes_.nextAt=budgetStore_.getUInt("af_next",0);
    // Extend an old two-minute deadline once, including across power loss.
    // Persist the extended deadline before marking migration complete.
    if (budgetStore_.getUInt("af_period",120)<flight::AirframesSchedule::interval) {
      if (airframes_.nextAt) airframes_.nextAt+=60;
      budgetStoreReady_=budgetStore_.putUInt("af_next",airframes_.nextAt)==sizeof(uint32_t) &&
        budgetStore_.putUInt("af_period",flight::AirframesSchedule::interval)==sizeof(uint32_t);
    }
  }
}
void FlightService::publish(const flight::Snapshot& data) {
  if (mutex_) xSemaphoreTake(mutex_,portMAX_DELAY);
  data_=data;
  if (mutex_) xSemaphoreGive(mutex_);
}
void FlightService::restoreSession() {
  savedSession_=budgetStoreReady_ ? budgetStore_.getString("af_session","") : String();
  if (savedSession_.isEmpty() || savedSession_.length()>512) return;
  JsonDocument record;
  if (!deserializeJson(record,savedSession_)) flight::restoreSession(record.as<JsonVariantConst>(),work_);
}
bool FlightService::saveSession() {
  if (!budgetStoreReady_) return false;
  JsonDocument record;
  if (!flight::writeSession(work_,record)) return false;
  String encoded; serializeJson(record,encoded);
  if (encoded==savedSession_) return true;
  if (budgetStore_.putString("af_session",encoded)==encoded.length()) {savedSession_=encoded;return true;}
  else {
    work_.failed=true;
    snprintf(work_.message,sizeof(work_.message),"Unable to save flight identity");
  }
  return false;
}
bool FlightService::due(uint32_t now) {
  const AppConfig cfg=config_->get();
  const auto target=flightTarget(cfg);
  const bool changed=!flight::sameFlight(work_.target,target);
  if (changed) {routeAttempted_=false;arrivalCheckAt_=0;}
  flight::configure(work_,target);
  if (changed) restoreSession();
  if(work_.arrivedAt) {
    // Persist completion before disarming. The conditional save cannot disable
    // a different journey edited from the phone while this task was running.
    if(saveSession() && work_.target.enabled && config_->finishFlightAtomic(work_.target))work_.target.enabled=false;
    publish(work_);return false;
  }
  const uint32_t epoch=static_cast<uint32_t>(time(nullptr));
  work_.airframesNextAt=airframes_.nextAt;
  publish(work_);
  const auto phase=flight::phase(work_,epoch,now);
  if (cfg.airframesApiKey.isEmpty() && phase!=flight::Phase::Disabled && phase!=flight::Phase::Scheduled &&
      phase!=flight::Phase::ClockWaiting && phase!=flight::Phase::Expired) {
    work_.failed=true;
    snprintf(work_.message,sizeof(work_.message),"Add Airframes API key in phone settings");
    publish(work_); return false;
  }
  return validFlightConfig(cfg) && !work_.stoppedOnGround && phase!=flight::Phase::Disabled && phase!=flight::Phase::Scheduled &&
    phase!=flight::Phase::ClockWaiting && phase!=flight::Phase::Expired &&
    (!routeAttempted_ || (budgetStoreReady_ && airframes_.due(epoch)) ||
     (fallbackDue(epoch) && flight::needsFallback(work_,now,epoch)));
}
void FlightService::snapshot(flight::Snapshot* output) const {
  if (!output) return;
  if (mutex_) xSemaphoreTake(mutex_,portMAX_DELAY);
  *output=data_;
  if (mutex_) xSemaphoreGive(mutex_);
  output->phase=flight::phase(*output,static_cast<uint32_t>(time(nullptr)),millis());
}
void FlightService::refresh() {
  const String apiKey=config_->get().airframesApiKey;
  if (apiKey.isEmpty()) return;
  const flight::Target requested=work_.target;
  JsonDocument doc;
  uint32_t retryAfter=0;
  const uint32_t epoch=static_cast<uint32_t>(time(nullptr));
  const bool routeRequest=!routeAttempted_;
  const bool fallbackOnly=!routeRequest && (!budgetStoreReady_ || !airframes_.due(epoch));
  const bool arrivalRequest=!routeRequest && work_.hasPosition && work_.airframesFlightId && epoch>=arrivalCheckAt_;
  String url,body;
  if (fallbackOnly) {
    refreshFallback();
    return;
  }
  if (routeRequest) {
    routeAttempted_=true; // Reference airports are optional, including on error.
    url="https://api.adsbdb.com/v0/callsign/"+String(requested.callsign[0] ? requested.callsign : requested.number);
  } else {
    if (!budgetStoreReady_ || !airframes_.due(epoch)) return;
    airframes_.consume(epoch);
    if (budgetStore_.putUInt("af_next",airframes_.nextAt)!=sizeof(uint32_t)) {
      budgetStoreReady_=false;
      work_.failed=true;
      snprintf(work_.message,sizeof(work_.message),"Unable to save request budget");
      publish(work_); return;
    }
    if(arrivalRequest) {
      char identifier[24] {};snprintf(identifier,sizeof(identifier),"%llu",static_cast<unsigned long long>(work_.airframesFlightId));
      url="https://api.airframes.io/v1/flights/"+String(identifier);
    } else {
      JsonDocument query;
      auto group=query["query"];
      group["group"]="all";
      auto children=group["children"].to<JsonArray>();
      auto position=children.add<JsonObject>();
      position["field"]="has_position"; position["op"]="is"; position["value"]=true;
      if (work_.hex[0]) {
        auto hex=children.add<JsonObject>();
        hex["field"]="hex"; hex["op"]="is"; hex["value"]=work_.hex;
      } else {
        auto any=children.add<JsonObject>(); any["group"]="any";
        auto identifiers=any["children"].to<JsonArray>();
        char padded[9] {}; flight::acarsIdentifier(requested.number,true,padded,sizeof(padded));
        const char* values[]={requested.number,work_.callsign,padded};
        for (const char* value:values) if (value[0]) {
          auto item=identifiers.add<JsonObject>();
          item["field"]="callsign"; item["op"]="contains"; item["value"]=value;
        }
      }
      // Fetch several reports together to infer motion and reject substring hits
      // such as AF1748. The decoder still validates exact identity and timestamps.
      // Several receivers can report the same point. Keep enough history to
      // find two genuinely distinct positions without making another request.
      query["timeframe"]="last-day"; query["limit"]=16;
      serializeJson(query,body);
      url="https://api.airframes.io/v1/messages/search";
    }
  }
  const int code=fetchJson(url,doc,retryAfter,body,arrivalRequest,routeRequest ? String() : apiKey);
  const uint32_t now=millis(),finishedEpoch=static_cast<uint32_t>(time(nullptr));
  if (!routeRequest) {
    if (arrivalRequest) arrivalCheckAt_=finishedEpoch+600;
    if (code==200) airframes_.success(); else airframes_.failure(finishedEpoch,retryAfter);
    if (retryAfter && airframes_.nextAt<finishedEpoch+retryAfter) airframes_.nextAt=finishedEpoch+retryAfter;
    budgetStore_.putUInt("af_next",airframes_.nextAt);
  }
  // A phone edit while HTTP was running invalidates that response; the persisted
  // provider cadence is shared across targets and is intentionally retained.
  const auto current=flightTarget(config_->get());
  if (!flight::sameFlight(requested,current)) {
    routeAttempted_=false; flight::configure(work_,current); restoreSession(); publish(work_); return;
  }
  if (routeRequest) {
    if (code==200) flight::decodeRoute(doc.as<JsonVariantConst>(),work_);
    if (!work_.callsign[0] && requested.callsign[0]) snprintf(work_.callsign,sizeof(work_.callsign),"%s",requested.callsign);
    work_.source=flight::Source::Airframes;
    snprintf(work_.message,sizeof(work_.message),"Finding aircraft via Airframes");
  } else if(arrivalRequest) {
    work_.arrivalHttpStatus=code;work_.arrivalCheckedAt=finishedEpoch;
    if(code==200)flight::applyFlightArrival(doc.as<JsonVariantConst>(),work_,finishedEpoch);
  } else {
    work_.airframesHttpStatus=code;
    work_.airframesCheckedAt=finishedEpoch;
    work_.airframesNextAt=airframes_.nextAt;
    const bool decoded=code==200 && flight::decodeAirframes(doc.as<JsonVariantConst>(),work_,now,finishedEpoch);
    if (!decoded) {
      if (code==200) {
        airframes_.failure(finishedEpoch);
        budgetStore_.putUInt("af_next",airframes_.nextAt);
        work_.airframesNextAt=airframes_.nextAt;
      }
      work_.failed=true;
      snprintf(work_.message,sizeof(work_.message),"%s (%d)",code==429 ? "Airframes limit; retry delayed" :
        code==401 ? "Airframes key missing or invalid" : code==403 ? "Airframes key scope or plan denied" : "Airframes data unavailable",code);
    }
  }
  saveSession();
  if (!arrivalRequest && fallbackDue(time(nullptr)) && flight::needsFallback(work_,millis(),time(nullptr))) {
    refreshFallback();
    return;
  }
  publish(work_);
}
void FlightService::refreshFallback() {
  const auto target=work_.target;
  // Independent provider cooldowns. Only send the resolved public callsign.
  for (const bool secondary : {false,true}) {
    uint32_t& deadline=secondary ? adsbFiNextAt_ : fallbackNextAt_;
    if (time(nullptr)<deadline) continue;
    JsonDocument doc;
    uint32_t retry=0;
    const char* base=secondary ? "https://opendata.adsb.fi/api/v2/callsign/" : "https://api.adsb.lol/v2/callsign/";
    const int code=fetchJson(String(base)+work_.callsign,doc,retry);
    const uint32_t epoch=time(nullptr);
    deadline=epoch+std::max<uint32_t>(retry,code==200 ? 30 : 120);
    if (!flight::sameFlight(target,flightTarget(config_->get()))) return;
    if (secondary) {
      work_.adsbFiHttpStatus=code;
      work_.adsbFiCheckedAt=epoch;
    } else {
      work_.fallbackHttpStatus=code;
      work_.fallbackCheckedAt=epoch;
    }
    const auto source=secondary ? flight::Source::AdsbFi : flight::Source::AdsbLol;
    if (code==200 && flight::decodeFallback(doc.as<JsonVariantConst>(),work_,millis(),epoch,source)) break;
  }
  nextLookup_=time(nullptr)+30;
  publish(work_);
}
}
