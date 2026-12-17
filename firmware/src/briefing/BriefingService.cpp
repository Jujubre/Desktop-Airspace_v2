#include "briefing/BriefingService.h"
#include "briefing/BriefingDecode.h"
#include "weather/WeatherFormat.h"
#include <HTTPClient.h>
#include "network/CooperativeTlsClient.h"
#include "network/CooperativeJsonReader.h"
#include <esp_heap_caps.h>
#include <time.h>
namespace micro_radar {
namespace {
class BriefingAllocator : public ArduinoJson::Allocator {
 public:
  void* allocate(size_t n) override {return heap_caps_malloc(n,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);}
  void deallocate(void* p) override {heap_caps_free(p);}
  void* reallocate(void* p,size_t n) override {return heap_caps_realloc(p,n,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);}
};
class BriefingBody : public Stream {
 public:
  static constexpr size_t capacity=512*1024;
  uint8_t* bytes=static_cast<uint8_t*>(heap_caps_malloc(capacity+1,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
  size_t length=0;
  ~BriefingBody() override {heap_caps_free(bytes);}
  size_t write(uint8_t b) override{return write(&b,1);}
  size_t write(const uint8_t* data,size_t n) override {
    if(!bytes||n>capacity-length)return 0;
    memcpy(bytes+length,data,n);length+=n;bytes[length]=0;return n;
  }
  int available() override{return 0;}int read() override{return -1;}int peek() override{return -1;}void flush() override{}
};
}
void BriefingService::begin() {
  mutex_=xSemaphoreCreateMutex();
  data_=static_cast<BriefingSnapshot*>(heap_caps_calloc(1,sizeof(BriefingSnapshot),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
  work_=static_cast<BriefingProduct*>(heap_caps_calloc(1,sizeof(BriefingProduct),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
  Serial.printf("Local briefing: storage=%s\n",data_&&work_?"ready":"unavailable");
}
bool BriefingService::due(double lat,double lon,uint32_t now) {
  if(!data_||!work_)return false;
  if(mutex_)xSemaphoreTake(mutex_,portMAX_DELAY);
  if(fabs(lat-latitude_)>.000001||fabs(lon-longitude_)>.000001) {
    latitude_=lat;longitude_=lon;memset(data_,0,sizeof(*data_));next_=0;
  }
  bool ready=false;
  for(unsigned i=0;i<2;++i) {
    const unsigned index=(next_+i)%2;const auto& product=index?data_->sigmets:data_->pireps;
    if(briefing::due(product,lastAttemptMs_[index],now)){next_=index;ready=true;break;}
  }
  if(mutex_)xSemaphoreGive(mutex_);return ready;
}
void BriefingService::snapshot(double lat,double lon,BriefingSnapshot* out) const {
  if(!out)return;
  if(mutex_)xSemaphoreTake(mutex_,portMAX_DELAY);
  if(data_&&fabs(lat-latitude_)<=.000001&&fabs(lon-longitude_)<=.000001)*out=*data_;
  else memset(out,0,sizeof(*out));
  if(mutex_)xSemaphoreGive(mutex_);
}
bool BriefingService::fetch(bool sigmet,double lat,double lon,uint32_t& epoch) {
  weather::QueryBox boxes[2];const unsigned boxCount=sigmet?1:weather::queryBoxes(lat,lon,boxes);
  for(unsigned i=0;i<boxCount;++i) {
    char url[220] {};
    if(sigmet)snprintf(url,sizeof(url),"https://aviationweather.gov/api/data/sigmet?format=json");
    else snprintf(url,sizeof(url),"https://aviationweather.gov/api/data/pirep?format=json&age=6&bbox=%.3f,%.3f,%.3f,%.3f",
      floor(boxes[i].south*1000)/1000,floor(boxes[i].west*1000)/1000,ceil(boxes[i].north*1000)/1000,ceil(boxes[i].east*1000)/1000);
    network::CooperativeTlsClient client;HTTPClient http;
    client.setInsecure();client.setHandshakeTimeout(5);client.setTimeout(8);
    http.setConnectTimeout(6000);http.setTimeout(8000);http.setReuse(false);http.useHTTP10(true);
    http.setUserAgent("DesktopAirspace/0.1 (github.com/Jujubre/Desktop-Airspace_v2)");
    const char* headers[]={"Date"};http.collectHeaders(headers,1);
    if(!http.begin(client,url))return false;
    const int code=http.GET();const uint32_t serverTime=weather::httpDate(http.header("Date").c_str());
    if(serverTime)epoch=serverTime;
    else if(time(nullptr)>1700000000)epoch=time(nullptr);
    if(code==204){http.end();continue;}
    if(code!=200){Serial.printf("Local briefing %s failed: HTTP %d\n",sigmet?"SIGMET":"PIREP",code);http.end();return false;}
    BriefingBody body;
    if(!body.bytes||http.getSize()>static_cast<int>(BriefingBody::capacity)||http.writeToStream(&body)<0) {
      Serial.println("Local briefing response unavailable or too large");http.end();return false;
    }
    http.end();
    BriefingAllocator allocator;JsonDocument doc(&allocator);
    network::CooperativeJsonReader reader(reinterpret_cast<const char*>(body.bytes),body.length,[]{vTaskDelay(1);});
    const auto error=deserializeJson(doc,reader);
    if(error||!doc.is<JsonArray>()){Serial.println("Local briefing: invalid response");return false;}
    if(sigmet)briefing::sigmets(doc.as<JsonArrayConst>(),lat,lon,epoch,*work_,[]{vTaskDelay(1);});
    else briefing::pireps(doc.as<JsonArrayConst>(),lat,lon,epoch,*work_,[]{vTaskDelay(1);});
  }
  return true;
}
void BriefingService::refresh(double lat,double lon) {
  if(!data_||!work_)return;
  const unsigned index=next_;const bool sigmet=index!=0;
  lastAttemptMs_[index]=millis();
  if(mutex_)xSemaphoreTake(mutex_,portMAX_DELAY);
  auto& target=sigmet?data_->sigmets:data_->pireps;target.loading=true;++data_->revision;
  uint32_t epoch=briefing::currentEpoch(*data_,millis());
  if(mutex_)xSemaphoreGive(mutex_);
  memset(work_,0,sizeof(*work_));const bool ok=fetch(sigmet,lat,lon,epoch);
  if(mutex_)xSemaphoreTake(mutex_,portMAX_DELAY);
  briefing::publish(target,*work_,ok,epoch);
  if(epoch){data_->referenceEpoch=epoch;data_->receivedMs=millis();}
  ++data_->revision;next_=(index+1)%2;
  Serial.printf("Local briefing %s: stored=%u total=%u skipped=%u updated=%u\n",sigmet?"SIGMET":"PIREP",target.count,target.total,target.skipped,ok?1:0);
  if(mutex_)xSemaphoreGive(mutex_);
}
String BriefingService::statusJson(double lat,double lon) const {
  JsonDocument doc;doc["radiusNm"]=kBriefingRadiusNm;doc["pirepLookbackHours"]=6;doc["source"]="AviationWeather.gov / NOAA";
  if(mutex_)xSemaphoreTake(mutex_,portMAX_DELAY);
  const bool matched=data_&&fabs(lat-latitude_)<=.000001&&fabs(lon-longitude_)<=.000001;
  doc["locationMatches"]=matched;
  if(matched) {
    const uint32_t now=briefing::currentEpoch(*data_,millis());doc["referenceEpoch"]=now;
    for(unsigned i=0;i<2;++i) {
      const auto& p=i?data_->sigmets:data_->pireps;auto j=doc[i?"sigmets":"pireps"].to<JsonObject>();
      j["count"]=briefing::visible(p,i!=0,now);j["stored"]=p.count;j["totalAtFetch"]=p.total;j["skipped"]=p.skipped;
      j["fetched"]=p.fetched;j["failed"]=p.failed;j["loading"]=p.loading;j["checkedAt"]=p.checkedAt;j["limited"]=p.limited;
    }
  }
  if(mutex_)xSemaphoreGive(mutex_);
  String text;serializeJson(doc,text);return text;
}
}
