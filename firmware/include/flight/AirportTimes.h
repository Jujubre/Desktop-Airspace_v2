#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace micro_radar { namespace flight {
#include "AirportTimes.inc"

// Compute airport clocks independently of the radar's process-wide TZ setting.
inline bool airportClock(const char* code,uint32_t stamp,uint32_t& local) {
  if(stamp<zoneBegin || stamp>=zoneEnd || strlen(code)!=3)return false;
  unsigned key=0;
  for(int i=0;i<3;++i){
    if(code[i]<'A'||code[i]>'Z')return false;
    key=key*26+code[i]-'A';
  }
  const int mask=1<<(key&7);
  if(!(airportMask[key/8]&mask))return false;
  unsigned rank=__builtin_popcount(airportMask[key/8]&(mask-1));
  for(unsigned i=0;i<key/8;++i)rank+=__builtin_popcount(airportMask[i]);
  const unsigned zone=airportZone[rank];
  const uint32_t hour=(stamp-zoneBegin)/3600;
  unsigned i=zoneStart[zone];
  while(i+1<zoneStart[zone+1] && (zoneChanges[i+1]>>11)<=hour)++i;
  const int minutes=int(zoneChanges[i]&2047)-1024;
  local=stamp+minutes*60;
  return true;
}
inline bool coherentArrival(uint32_t departure,uint32_t arrival){
  return !departure || (arrival>=departure && arrival-departure<172800U);
}
inline void airportTimeText(char* buf,size_t size,uint32_t stamp,uint32_t reference){
  if(!stamp){snprintf(buf,size,"--:--");return;}
  const int days=reference ? int(stamp/86400)-int(reference/86400) : 0;
  snprintf(buf,size,"%02u:%02u",unsigned(stamp/3600%24),unsigned(stamp/60%60));
  if(days && strlen(buf)<size)snprintf(buf+strlen(buf),size-strlen(buf)," %+d",days);
}
} }
