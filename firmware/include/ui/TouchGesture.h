#pragma once

#include <stdint.h>

namespace micro_radar {

struct TouchPoint {
  uint16_t x;
  uint16_t y;
};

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
