#include "flight/RemoteControlService.h"
#include "network/CooperativeTlsClient.h"
#include <HTTPClient.h>
#include <esp_heap_caps.h>

extern const uint8_t remoteRootBundleStart[] asm("_binary_x509_crt_bundle_start");
extern const uint8_t remoteRootBundleEnd[] asm("_binary_x509_crt_bundle_end");

namespace micro_radar {
namespace {
class Guard {
 public:explicit Guard(SemaphoreHandle_t m):mutex(m){if(mutex)xSemaphoreTake(mutex,portMAX_DELAY);}
  ~Guard(){if(mutex)xSemaphoreGive(mutex);}
 private:SemaphoreHandle_t mutex;
};
class Body : public Stream {
 public:
  static constexpr size_t limit=2048;
  uint8_t* data=static_cast<uint8_t*>(heap_caps_malloc(limit+1,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
  size_t length {};
  ~Body()override{heap_caps_free(data);}
  size_t write(uint8_t byte)override{return write(&byte,1);}
  size_t write(const uint8_t* bytes,size_t size)override{if(!data||size>limit-length)return 0;memcpy(data+length,bytes,size);length+=size;data[length]=0;return size;}
  int available()override{return 0;}int read()override{return -1;}int peek()override{return -1;}void flush()override{}
};
int sync(const remote::Connection& connection,uint64_t applied,const char* error,JsonDocument& result,uint32_t& retry) {
  network::CooperativeTlsClient client;
  // Remote commands require authenticated TLS and hostname verification.
  // No account-specific certificates or deployment hostnames are compiled in.
  client.setCACertBundle(remoteRootBundleStart,remoteRootBundleEnd-remoteRootBundleStart);
  client.setHandshakeTimeout(7);
  HTTPClient http;http.setConnectTimeout(4000);http.setTimeout(7000);http.setReuse(false);
  http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
  http.setUserAgent("AirspaceRemote/1.0");
  const char* headers[]={"Retry-After"};http.collectHeaders(headers,1);
  const String url=String(connection.origin)+"/api/device/"+connection.id+"/sync";
  if(!http.begin(client,url))return -1;
  http.addHeader("Authorization",String("Bearer ")+connection.token);
  http.addHeader("Content-Type","application/json");
  JsonDocument request;request["appliedVersion"]=applied;request["error"]=error;
  String payload;serializeJson(request,payload);
  int code=http.POST(payload);
  if(code==429||code==503){
    const String value=http.header("Retry-After");char* end=nullptr;const unsigned long seconds=strtoul(value.c_str(),&end,10);
    retry=end!=value.c_str()&&!*end ? (seconds>86400?86400:seconds):300;
  }
  if(code==401||code==403)retry=900;
  if(code==200){Body body;if(!body.data||http.getSize()>static_cast<int>(Body::limit)||http.writeToStream(&body)<0||deserializeJson(result,body.data,body.length))code=-2;}
  http.end();return code;
}
}
void RemoteControlService::begin(ConfigManager* config) {
  config_=config;mutex_=xSemaphoreCreateMutex();ready_=store_.begin("follow_remote",false);
  if(!ready_)return;
  const String saved=store_.getString("connection","");if(saved.isEmpty())return;
  JsonDocument doc;if(deserializeJson(doc,saved))return;
  const char* origin=doc["origin"]|"",*id=doc["id"]|"",*token=doc["token"]|"";
  if(strlen(origin)>=sizeof(connection_.origin)||strlen(id)>=sizeof(connection_.id)||strlen(token)>=sizeof(connection_.token))return;
  snprintf(connection_.origin,sizeof(connection_.origin),"%s",origin);snprintf(connection_.id,sizeof(connection_.id),"%s",id);snprintf(connection_.token,sizeof(connection_.token),"%s",token);
  paired_=remote::validConnection(connection_);appliedVersion_=doc["version"]|uint64_t(0);
  const String phone=store_.getString("phone_url","");
  if(paired_ && remote::validPhoneLink(phone.c_str(),connection_))phoneLink_=phone;
  snprintf(message_,sizeof(message_),"%s",paired_?"Waiting for secure relay":"Remote pairing invalid");
}
bool RemoteControlService::storeConnection(const remote::Connection& connection,uint64_t version) {
  JsonDocument doc;doc["origin"]=connection.origin;doc["id"]=connection.id;doc["token"]=connection.token;doc["version"]=version;
  String value;serializeJson(doc,value);return ready_&&store_.putString("connection",value)>0;
}
bool RemoteControlService::pair(const char* origin,const char* id,const char* token) {
  remote::Connection next;
  if(strlen(origin)>=sizeof(next.origin)||strlen(id)>=sizeof(next.id)||strlen(token)>=sizeof(next.token))return false;
  snprintf(next.origin,sizeof(next.origin),"%s",origin);snprintf(next.id,sizeof(next.id),"%s",id);snprintf(next.token,sizeof(next.token),"%s",token);
  if(!remote::validConnection(next))return false;
  Guard guard(mutex_);if(!storeConnection(next,0))return false;
  phoneLink_="";store_.remove("phone_url");
  connection_=next;appliedVersion_=0;paired_=true;++generation_;poll_=remote::Poll{};lastSync_=0;lastHttp_=0;error_[0]=0;
  snprintf(message_,sizeof(message_),"Waiting for secure relay");return true;
}
bool RemoteControlService::unpair() {
  Guard guard(mutex_);if(!ready_)return false;
  if(store_.isKey("phone_url")&&!store_.remove("phone_url"))return false;
  if(store_.isKey("connection")&&!store_.remove("connection"))return false;
  connection_=remote::Connection{};paired_=false;appliedVersion_=0;++generation_;error_[0]=0;
  phoneLink_="";
  snprintf(message_,sizeof(message_),"Remote control disconnected");return true;
}
bool RemoteControlService::setPhoneLink(const char* url) {
  Guard guard(mutex_);
  if(!ready_ || !paired_ || strlen(url)>=320 || !remote::validPhoneLink(url,connection_))return false;
  if(store_.putString("phone_url",url)!=strlen(url))return false;
  phoneLink_=url;return true;
}
void RemoteControlService::copyPhoneLink(char* output,size_t size) const {
  Guard guard(mutex_);if(size)snprintf(output,size,"%s",paired_?phoneLink_.c_str():"");
}
bool RemoteControlService::due(uint32_t now) {
  Guard guard(mutex_);return paired_&&time(nullptr)>=1700000000&&poll_.due(now);
}
void RemoteControlService::refresh() {
  remote::Connection connection;uint64_t applied;uint32_t generation;char error[24] {};
  {Guard guard(mutex_);if(!paired_||!poll_.due(millis()))return;connection=connection_;applied=appliedVersion_;generation=generation_;snprintf(error,sizeof(error),"%s",error_);poll_.start(millis());}
  JsonDocument response;uint32_t retry=0;const int code=sync(connection,applied,error,response,retry);
  Guard guard(mutex_);if(generation!=generation_||!paired_)return;
  lastHttp_=code;lastSync_=static_cast<uint32_t>(time(nullptr));
  if(code!=200){poll_.failure(retry);snprintf(message_,sizeof(message_),"Secure relay unavailable (%d); keeping local settings",code);return;}
  flight::Target target;uint64_t version=0;
  const auto decision=remote::decodeDesired(response.as<JsonVariantConst>(),appliedVersion_,target,version);
  if(decision==remote::Decision::Invalid){poll_.failure();snprintf(error_,sizeof(error_),"invalid_config");snprintf(message_,sizeof(message_),"Remote command rejected; keeping local settings");return;}
  poll_.success();
  if(decision==remote::Decision::Unchanged){snprintf(message_,sizeof(message_),"Secure relay connected");return;}
  if(!config_->saveFlightAtomic(target)||!storeConnection(connection_,version)){
    snprintf(error_,sizeof(error_),"save_failed");snprintf(message_,sizeof(message_),"Remote command could not be saved");return;
  }
  appliedVersion_=version;error_[0]=0;snprintf(message_,sizeof(message_),"Remote flight settings applied");
}
String RemoteControlService::statusJson() const {
  Guard guard(mutex_);JsonDocument doc;
  doc["paired"]=paired_;doc["appliedVersion"]=appliedVersion_;doc["lastSync"]=lastSync_;doc["httpStatus"]=lastHttp_;
  doc["message"]=message_;doc["pollIntervalSec"]=poll_.intervalMs/1000;
  doc["phoneLinkConfigured"]=!phoneLink_.isEmpty();
  // Origin/account subdomain and credentials are deliberately omitted.
  String value;serializeJson(doc,value);return value;
}
}
