#include "flight/RemoteProtocol.h"
#include <cassert>
#include <cstring>
using namespace micro_radar;
int main(){
 remote::Connection connection;
 strcpy(connection.origin,"https://control.example.workers.dev");strcpy(connection.id,"0123456789abcdef0123456789abcdef");memset(connection.token,'D',43);connection.token[43]=0;
 assert(remote::validConnection(connection));
 char phone[320] {};snprintf(phone,sizeof(phone),"%s/#device=%s&key=EEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEE",connection.origin,connection.id);
 assert(remote::validPhoneLink(phone,connection));
 auto wrongLink=connection;strcpy(wrongLink.id,"1123456789abcdef0123456789abcdef");assert(!remote::validPhoneLink(phone,wrongLink));
 strcpy(wrongLink.origin,"https://other.example.workers.dev");assert(!remote::validPhoneLink(phone,wrongLink));
 snprintf(phone,sizeof(phone),"%s/#device=%s&key=%s",connection.origin,connection.id,connection.token);assert(!remote::validPhoneLink(phone,connection));
 assert(!remote::validPhoneLink("https://evil.example/",connection));
 for(const char* value:{"http://control.example.workers.dev","https://control.example.workers.dev/redirect","https://control.example.workers.dev@evil.example","https://control.example.workers.dev.evil.example","https://127.0.0.1","https://control.example.workers.dev:443","https://example.workers.dev"}){
  auto bad=connection;strcpy(bad.origin,value);assert(!remote::validConnection(bad));
 }
 JsonDocument doc;assert(!deserializeJson(doc,R"({"ok":true,"desired":{"version":1797540000000,"settings":{"enabled":true,"autoSwitch":true,"name":"Phil","flight":"AF174","callsign":"","date":"2026-12-17"}}})"));
 flight::Target target;uint64_t version=0;
 assert(remote::decodeDesired(doc.as<JsonVariantConst>(),0,target,version)==remote::Decision::Apply);
 assert(version==1797540000000ULL&&!strcmp(target.number,"AF174")&&target.enabled);
 assert(remote::decodeDesired(doc.as<JsonVariantConst>(),version,target,version)==remote::Decision::Unchanged);
 assert(remote::decodeDesired(doc.as<JsonVariantConst>(),1797550000000ULL,target,version)==remote::Decision::Unchanged);
 doc["desired"]["settings"]["wifiPassword"]="forbidden";
 assert(remote::decodeDesired(doc.as<JsonVariantConst>(),0,target,version)==remote::Decision::Invalid);
 doc["desired"]["settings"].remove("wifiPassword");doc["desired"]["settings"]["enabled"]="true";
 assert(remote::decodeDesired(doc.as<JsonVariantConst>(),0,target,version)==remote::Decision::Invalid);
 doc["desired"]["settings"]["enabled"]=true;doc["desired"]["settings"]["date"]="2026-02-29";
 assert(remote::decodeDesired(doc.as<JsonVariantConst>(),0,target,version)==remote::Decision::Invalid);
 doc["desired"]=nullptr;assert(remote::decodeDesired(doc.as<JsonVariantConst>(),0,target,version)==remote::Decision::Unchanged);
 remote::Poll poll;assert(poll.due(0));poll.start(UINT32_MAX-10000);assert(!poll.due(1000)&&poll.due(50000));
 poll.failure(3600);assert(poll.intervalMs==3600000);poll.success();assert(poll.intervalMs==60000);
}
