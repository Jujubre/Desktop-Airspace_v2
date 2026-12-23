#pragma once
#include "FlightDecode.h"

namespace micro_radar { namespace remote {
struct Connection { char origin[193] {},id[33] {},token[44] {}; };
inline bool validPhoneLink(const char* url,const Connection& connection) {
  char prefix[256] {};snprintf(prefix,sizeof(prefix),"%s/#device=%s&key=",connection.origin,connection.id);
  const size_t length=strlen(prefix);
  if(strlen(url)!=length+43 || strncmp(url,prefix,length))return false;
  const char* key=url+length;
  if(!strcmp(key,connection.token))return false;
  for(const char* p=key;*p;++p)if(!((*p>='a'&&*p<='z')||(*p>='A'&&*p<='Z')||(*p>='0'&&*p<='9')||*p=='-'||*p=='_'))return false;
  return true;
}
inline bool validConnection(const Connection& c) {
  if(strncmp(c.origin,"https://",8)||strlen(c.id)!=32||strlen(c.token)!=43)return false;
  for(const char* p=c.id;*p;++p)if(!((*p>='a'&&*p<='f')||(*p>='0'&&*p<='9')))return false;
  for(const char* p=c.token;*p;++p)if(!((*p>='a'&&*p<='z')||(*p>='A'&&*p<='Z')||(*p>='0'&&*p<='9')||*p=='-'||*p=='_'))return false;
  const char* host=c.origin+8;const size_t size=strlen(host);constexpr const char* suffix=".workers.dev";
  const size_t suffixSize=strlen(suffix);
  if(size<=suffixSize||strcmp(host+size-suffixSize,suffix))return false;
  unsigned length=0,labels=0;char previous=0;
  for(size_t i=0;i<size-suffixSize;++i){
    const char value=host[i];
    if(value=='.'){if(!length||length>63||previous=='-')return false;++labels;length=0;}
    else{if(!((value>='a'&&value<='z')||(value>='0'&&value<='9')||value=='-')||(!length&&value=='-'))return false;++length;}
    previous=value;
  }
  return labels==1&&length&&length<=63&&previous!='-';
}
enum class Decision { Unchanged, Apply, Invalid };
inline Decision decodeDesired(JsonVariantConst root,uint64_t applied,flight::Target& target,uint64_t& version) {
  if(!root["ok"].is<bool>()||!root["ok"].as<bool>())return Decision::Invalid;
  if(root["desired"].isNull())return Decision::Unchanged;
  const auto desired=root["desired"];
  if(!desired["version"].is<uint64_t>())return Decision::Invalid;
  version=desired["version"].as<uint64_t>();
  if(!version||version>9007199254740991ULL)return Decision::Invalid;
  if(version<=applied)return Decision::Unchanged; // KV propagation may return an older value.
  const auto settings=desired["settings"].as<JsonObjectConst>();
  if(settings.isNull()||settings.size()!=6||!settings["enabled"].is<bool>()||!settings["autoSwitch"].is<bool>())return Decision::Invalid;
  const char* keys[]={"name","flight","callsign","date"};
  for(const char* key:keys)if(!settings[key].is<const char*>())return Decision::Invalid;
  const char* name=settings["name"],*number=settings["flight"],*callsign=settings["callsign"],*date=settings["date"];
  if(!name[0]||strlen(name)>=sizeof(target.name)||strlen(number)>=sizeof(target.number)||strlen(callsign)>=sizeof(target.callsign)||strlen(date)!=10)return Decision::Invalid;
  target.enabled=settings["enabled"];target.autoSwitch=settings["autoSwitch"];
  snprintf(target.name,sizeof(target.name),"%s",name);snprintf(target.date,sizeof(target.date),"%s",date);
  flight::normalizeIdentifier(number,target.number,sizeof(target.number));flight::normalizeIdentifier(callsign,target.callsign,sizeof(target.callsign));
  return flight::valid(target)&&flight::dateEpoch(target.date) ? Decision::Apply : Decision::Invalid;
}
struct Poll {
  uint32_t lastMs {},intervalMs {60000};
  uint8_t failures {};bool attempted {};
  bool due(uint32_t now) const{return !attempted||now-lastMs>=intervalMs;}
  void start(uint32_t now){attempted=true;lastMs=now;}
  void success(){failures=0;intervalMs=60000;}
  void failure(uint32_t retry=0){if(failures<5)++failures;intervalMs=60000U*(1U<<(failures-1));if(intervalMs>900000)intervalMs=900000;if(retry>86400)retry=86400;if(retry*1000U>intervalMs)intervalMs=retry*1000U;}
};
} }
