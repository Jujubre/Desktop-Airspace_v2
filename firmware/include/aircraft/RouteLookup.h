#pragma once
#include <stdint.h>
#include <stddef.h>
#include <cstring>
#include <cstdio>

namespace micro_radar {
enum class RouteLookupState : uint8_t { Unknown, Queued, Loading, Ready, NotFound, RetryLater };
inline bool routeLookupKey(const char* source,char* out,size_t size) {
  if (!out || !size) return false;
  size_t used=0; out[0]=0;
  for (const char* p=source ? source : "";*p;++p) {
    unsigned char c=*p;
    if (c==' ' || c=='\t' || c=='\r' || c=='\n') continue;
    if (c>='a' && c<='z') c-=32;
    if (!((c>='A' && c<='Z') || (c>='0' && c<='9') || c=='-') || used+1>=size) { out[0]=0; return false; }
    out[used++]=c;
  }
  out[used]=0;
  return used>=3;
}
inline bool sameRouteCallsign(const char* a,const char* b) {
  char first[17] {}, second[17] {};
  return routeLookupKey(a,first,sizeof(first)) && routeLookupKey(b,second,sizeof(second)) && !strcmp(first,second);
}
inline const char* routeLookupLabel(RouteLookupState state,uint32_t changedMs,uint32_t now,bool online,bool validCallsign) {
  if (!validCallsign) return "NO CALLSIGN";
  if (!online) return "OFFLINE";
  switch (state) {
    case RouteLookupState::Unknown:
    case RouteLookupState::Queued: return "WAITING NETWORK";
    case RouteLookupState::Loading: return now-changedMs<8000 ? "LOADING..." : "RETRY LATER";
    case RouteLookupState::Ready: return "NOT REPORTED";
    case RouteLookupState::NotFound: return "NOT AVAILABLE";
    case RouteLookupState::RetryLater: return "RETRY LATER";
  }
  return "NOT AVAILABLE";
}
struct RouteLookupRecord {
  char callsign[17] {}, airline[64] {}, origin[8] {}, destination[8] {};
  RouteLookupState state {};
  uint32_t updatedMs {};
};
class RouteLookupCache {
 public:
  const RouteLookupRecord* lookup(const char* callsign,uint32_t now) const {
    char key[17] {};
    if (!routeLookupKey(callsign,key,sizeof(key))) return nullptr;
    for (const auto& row:rows_) {
      if (!row.callsign[0] || strcmp(row.callsign,key)) continue;
      const uint32_t ttl=row.state==RouteLookupState::Ready ? 6U*3600*1000 :
        row.state==RouteLookupState::NotFound ? 30U*60*1000 : 30U*1000;
      return now-row.updatedMs<ttl ? &row : nullptr;
    }
    return nullptr;
  }
  void store(const RouteLookupRecord& input,uint32_t now) {
    char key[17] {};
    if (!routeLookupKey(input.callsign,key,sizeof(key))) return;
    if (input.state!=RouteLookupState::Ready && input.state!=RouteLookupState::NotFound && input.state!=RouteLookupState::RetryLater) return;
    RouteLookupRecord* target=nullptr;
    for (auto& row:rows_) if (!strcmp(row.callsign,key)) { target=&row; break; }
    if (!target) target=&rows_[cursor_++%32];
    *target=input;
    snprintf(target->callsign,sizeof(target->callsign),"%s",key);
    target->updatedMs=now;
  }
 private:
  RouteLookupRecord rows_[32] {};
  uint8_t cursor_ {};
};
}
