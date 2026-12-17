#include "weather/WeatherService.h"
#include "weather/WeatherDecode.h"
#include <HTTPClient.h>
#include "network/CooperativeTlsClient.h"
#include "network/CooperativeJsonReader.h"
#include <esp_heap_caps.h>
#include <time.h>

namespace micro_radar {
namespace {
class PsramAllocator : public ArduinoJson::Allocator {
 public:
  void* allocate(size_t size) override { return heap_caps_malloc(size,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT); }
  void deallocate(void* pointer) override { heap_caps_free(pointer); }
  void* reallocate(void* pointer,size_t size) override { return heap_caps_realloc(pointer,size,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT); }
};
class BoundedBody : public Stream {
 public:
  static constexpr size_t capacity=256*1024;
  uint8_t* bytes=static_cast<uint8_t*>(heap_caps_malloc(capacity+1,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
  size_t length=0;
  ~BoundedBody() override { heap_caps_free(bytes); }
  size_t write(uint8_t byte) override { return write(&byte,1); }
  size_t write(const uint8_t* data,size_t size) override {
    if (!bytes || size>capacity-length) return 0;
    memcpy(bytes+length,data,size); length+=size; bytes[length]=0; return size;
  }
  int available() override { return 0; }
  int read() override { return -1; }
  int peek() override { return -1; }
  void flush() override {}
};
}
void WeatherService::begin() { mutex_=xSemaphoreCreateMutex(); }
bool WeatherService::due(double lat,double lon,uint32_t now) {
  if (fabs(lat-latitude_)>0.000001 || fabs(lon-longitude_)>0.000001) {
    if (mutex_) xSemaphoreTake(mutex_,portMAX_DELAY);
    latitude_=lat; longitude_=lon; memset(&data_,0,sizeof(data_));
    snprintf(data_.status,sizeof(data_.status),"Finding nearby weather stations");
    if (mutex_) xSemaphoreGive(mutex_);
    attempted_=false;
  }
  return !attempted_ || now-lastAttemptMs_ >= (lastSucceeded_ ? 600000U : 60000U);
}
void WeatherService::snapshot(double lat,double lon,WeatherSnapshot* out) const {
  if (!out) return;
  if (mutex_) xSemaphoreTake(mutex_,portMAX_DELAY);
  if (fabs(lat-latitude_)<=0.000001 && fabs(lon-longitude_)<=0.000001) *out=data_;
  else { memset(out,0,sizeof(*out)); snprintf(out->status,sizeof(out->status),"Finding nearby weather stations"); }
  if (mutex_) xSemaphoreGive(mutex_);
}
bool WeatherService::fetch(bool taf,double lat,double lon) {
  weather::QueryBox boxes[2];
  const unsigned count=weather::queryBoxes(lat,lon,boxes);
  bool ok=true;
  for (unsigned i=0;i<count;++i) {
    char url[220] {};
    snprintf(url,sizeof(url),"https://aviationweather.gov/api/data/%s?format=json&bbox=%.5f,%.5f,%.5f,%.5f",
             taf ? "taf" : "metar",boxes[i].south,boxes[i].west,boxes[i].north,boxes[i].east);
    network::CooperativeTlsClient client;
    HTTPClient http;
    client.setInsecure();
    client.setHandshakeTimeout(5); // Same TLS transport policy as the existing map/aircraft providers.
    client.setTimeout(8);
    http.setConnectTimeout(6000);
    http.setTimeout(8000);
    http.setUserAgent("DesktopAirspace/0.1 (github.com/jujubre/Desktop-Airspace)");
    const char* headers[]={"Date"};
    http.collectHeaders(headers,1);
    if (!http.begin(client,url)) { ok=false; continue; }
    const int code=http.GET();
    const uint32_t serverTime=weather::httpDate(http.header("Date").c_str());
    if (serverTime) { work_.referenceEpoch=serverTime; work_.receivedMs=millis(); }
    else if (time(nullptr)>1700000000) { work_.referenceEpoch=time(nullptr); work_.receivedMs=millis(); }
    if (code==204) { http.end(); delay(100); continue; }
    if (code!=200) {
      Serial.printf("Weather %s failed: HTTP %d\n",taf ? "TAF" : "METAR",code);
      http.end(); ok=false; delay(100); continue;
    }
    BoundedBody body;
    if (!body.bytes || http.getSize()>static_cast<int>(BoundedBody::capacity) || http.writeToStream(&body)<0) {
      Serial.println("Weather response unavailable or too large");
      http.end(); ok=false; continue;
    }
    http.end();
    PsramAllocator allocator;
    JsonDocument doc(&allocator);
    network::CooperativeJsonReader reader(reinterpret_cast<const char*>(body.bytes),body.length,[]{vTaskDelay(1);});
    const auto error=deserializeJson(doc,reader);
    if (error || !doc.is<JsonArray>()) { ok=false; continue; }
    if (taf) weather::selectTaf(doc.as<JsonArrayConst>(),lat,lon,work_);
    else weather::selectMetar(doc.as<JsonArrayConst>(),lat,lon,work_);
    delay(100);
  }
  return ok;
}
void WeatherService::refresh(double lat,double lon) {
  if (mutex_) xSemaphoreTake(mutex_,portMAX_DELAY);
  data_.loading=true;
  if (mutex_) xSemaphoreGive(mutex_);
  memset(&work_,0,sizeof(work_));
  attempted_=true; lastAttemptMs_=millis();
  const bool metarOk=fetch(false,lat,lon);
  const bool tafOk=fetch(true,lat,lon);
  if (mutex_) xSemaphoreTake(mutex_,portMAX_DELAY);
  // Preserve a previous bulletin if its update failed, with its true timestamp.
  if (metarOk) {
    data_.hasMetar=work_.hasMetar;
    data_.metarDistanceNm=work_.metarDistanceNm; data_.observedAt=work_.observedAt;
    data_.current=work_.current; data_.metarTruncated=work_.metarTruncated;
    memcpy(data_.metarStation,work_.metarStation,sizeof(data_.metarStation));
    memcpy(data_.temperature,work_.temperature,sizeof(data_.temperature));
    memcpy(data_.rawMetar,work_.rawMetar,sizeof(data_.rawMetar));
  }
  if (tafOk) {
    data_.hasTaf=work_.hasTaf; data_.tafDistanceNm=work_.tafDistanceNm;
    data_.tafFrom=work_.tafFrom; data_.tafTo=work_.tafTo;
    data_.tafTruncated=work_.tafTruncated; data_.forecastCount=work_.forecastCount;
    memcpy(data_.tafStation,work_.tafStation,sizeof(data_.tafStation));
    memcpy(data_.rawTaf,work_.rawTaf,sizeof(data_.rawTaf));
    memcpy(data_.forecasts,work_.forecasts,sizeof(data_.forecasts));
  }
  if (work_.referenceEpoch) { data_.referenceEpoch=work_.referenceEpoch; data_.receivedMs=work_.receivedMs; }
  data_.loading=false; data_.updateFailed=!metarOk || !tafOk;
  lastSucceeded_=metarOk && tafOk;
  snprintf(data_.status,sizeof(data_.status),"%s",data_.updateFailed ? "Update failed - saved reports may be old" :
    !data_.hasMetar && !data_.hasTaf ? "No reports within 150 NM" : "AviationWeather.gov / NOAA");
  Serial.printf("Weather ready: METAR=%s TAF=%s periods=%u updated=%d\n",
                data_.hasMetar ? data_.metarStation : "-",data_.hasTaf ? data_.tafStation : "-",data_.forecastCount,lastSucceeded_ ? 1 : 0);
  if (data_.hasMetar) {
    char utc[32] {}, local[32] {};
    weather::utcTime(data_.observedAt,utc,sizeof(utc),true);
    weather::localWeatherTime(data_.observedAt,local,sizeof(local),true);
    Serial.printf("Weather clocks: UTC=%s LOCAL=%s\n",utc,local);
  }
  if (mutex_) xSemaphoreGive(mutex_);
}
}
