#pragma once
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <time.h>
namespace micro_radar { namespace weather {
#include "TimeZoneRules.inc"
inline bool configureLocalZone(const char* name) {
  const auto end=kZoneRules+sizeof(kZoneRules)/sizeof(kZoneRules[0]);
  const auto found=std::lower_bound(kZoneRules,end,name ? name : "",
    [](const ZoneRule& row,const char* key){ return strcmp(row.name,key)<0; });
  const bool valid=found!=end && name && !strcmp(found->name,name);
  if (setenv("TZ",valid ? found->rule : "UTC0",1)!=0) return false;
  tzset();
  return valid;
}

} }
