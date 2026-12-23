#pragma once
#include <stdint.h>
#include "flight/FlightTrack.h"
namespace micro_radar {
struct FlightAutoReturn {
  flight::Target journey {};
  bool handled=false;
  bool update(const flight::Snapshot& data) {
    if(!flight::sameJourney(journey,data.target)){journey=data.target;handled=false;}
    if(!data.arrivedAt || handled)return false;
    handled=true;return true;
  }
};
inline uint16_t flightZoomRange(uint16_t range) { return range<20 ? 20 : range>160 ? 160 : range; }
inline uint16_t flightZoomPermille(uint16_t range) { return 160000U/flightZoomRange(range); }
inline uint16_t stepFlightZoom(uint16_t range,int direction) {
  const uint16_t levels[]={160,110,80,55,40,20};
  if (direction>0) { for (auto value:levels) if(value<range)return value; return 20; }
  for (int i=5;i>=0;--i) if(levels[i]>range)return levels[i];
  return 160;
}
inline int flightZoomActionAt(int x,int y) {
  if (y<332 || y>372) return 0;
  if (x>=108 && x<=152) return -1;
  if (x>=328 && x<=372) return 1;
  return 0;
}
}
