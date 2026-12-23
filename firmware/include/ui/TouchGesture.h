#pragma once

#include <stdint.h>
#include <stdlib.h>

namespace micro_radar {

struct TouchPoint {
  uint16_t x;
  uint16_t y;
};

// Three horizontal screens: radar, weather, local briefing.
inline int swipedPage(int page,int startX,int startY,int x,int y,bool includeGlobe=false) {
  const int dx=x-startX,dy=abs(y-startY);
  if(abs(dx)<80 || dy*4>abs(dx)*3)return -1;
  const int count=includeGlobe?4:3;
  return (page+(dx<0?1:count-1))%count;
}
enum class BriefingAction { None, Pireps, Sigmets, Previous, Next, Back, FirstCard, SecondCard };
inline BriefingAction briefingActionAt(int x,int y,bool raw) {
  if(y>=410&&y<=450) {
    if(x>=104&&x<=184)return BriefingAction::Previous;
    if(x>=296&&x<=376)return BriefingAction::Next;
    if(raw&&x>=196&&x<=284)return BriefingAction::Back;
  }
  if(raw)return BriefingAction::None;
  if(y>=100&&y<=134) {
    if(x>=104&&x<=232)return BriefingAction::Pireps;
    if(x>=248&&x<=376)return BriefingAction::Sigmets;
  }
  if(x>=66&&x<=414) {
    if(y>=164&&y<=262)return BriefingAction::FirstCard;
    if(y>=274&&y<=372)return BriefingAction::SecondCard;
  }
  return BriefingAction::None;
}

enum class WeatherAction { None, Metar, Taf, Back, Previous, Next };
inline WeatherAction weatherActionAt(uint16_t x, uint16_t y, bool report) {
  if (y < 410 || y > 450) return WeatherAction::None;
  if (report) {
    if (x >= 196 && x <= 284) return WeatherAction::Back;
  } else {
    if (x >= 112 && x <= 232) return WeatherAction::Metar;
    if (x >= 248 && x <= 368) return WeatherAction::Taf;
  }
  return WeatherAction::None;
}
inline bool isWeatherSwipe(int startX, int startY, int x, int y, bool weatherOpen) {
  const int dx = weatherOpen ? x-startX : startX-x;
  const int dy = y > startY ? y-startY : startY-y;
  return dx >= 80 && dy*4 <= dx*3;
}
inline int reportSwipe(int startX, int startY, int x, int y) {
  const int dx = x > startX ? x-startX : startX-x;
  const int dy = y-startY;
  if (abs(dy) >= 70 && dx*4 <= abs(dy)*3) return dy < 0 ? 1 : -1;
  return 0;
}
inline bool isReportScroll(int startX, int startY, int x, int y) {
  const int dx = abs(x-startX), dy = abs(y-startY);
  return startX >= 76 && startX <= 404 && startY >= 128 && startY < 388 &&
         dy > 18 && dx*4 <= dy*3;
}
inline uint16_t reportScrollOffset(int startOffset, int startY, int y, int maximum) {
  const int offset = startOffset + startY - y;
  return offset < 0 ? 0 : offset > maximum ? maximum : offset;
}

enum class SetupAction { None, StartWifi, RetryWifi, Back };

inline SetupAction setupActionAt(uint16_t x, uint16_t y) {
  if (x >= 132 && x <= 348 && y >= 420 && y <= 456) return SetupAction::Back;
  if (x < 100 || x > 380) return SetupAction::None;
  if (y >= 302 && y <= 350) return SetupAction::StartWifi;
  if (y >= 360 && y <= 408) return SetupAction::RetryWifi;
  return SetupAction::None;
}

inline TouchPoint unrotateTouchPoint(TouchPoint p, uint8_t rotation) {
  switch (rotation & 0x03) {
    case 1: return {p.y, static_cast<uint16_t>(479 - p.x)};
    case 2: return {static_cast<uint16_t>(479 - p.x), static_cast<uint16_t>(479 - p.y)};
    case 3: return {static_cast<uint16_t>(479 - p.y), p.x};
    default: return p;
  }
}

inline bool isTouchDrag(int startX, int startY, int x, int y) {
  const int dx = x - startX;
  const int dy = y - startY;
  return dx * dx + dy * dy > 18 * 18;
}

inline bool isSetupSwipe(int startX, int startY, int x, int y) {
  const int dx = x > startX ? x - startX : startX - x;
  const int dy = y - startY;
  return startY <= 140 && dy >= 80 && dx * 4 <= dy * 3;
}

}  // namespace micro_radar
