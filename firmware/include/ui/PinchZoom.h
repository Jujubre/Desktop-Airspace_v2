#pragma once
#include "Gt911Touch.h"
#include <algorithm>
#include <cmath>

namespace micro_radar {
struct PinchUpdate {
  bool consumed {};
  bool commit {};
  uint16_t rangeNm {};
};
class PinchZoom {
 public:
  bool captured() const { return captured_; }
  bool preview() const { return captured_ && valid_; }
  uint16_t rangeNm() const { return previewRange_; }
  void cancel() { valid_=false; }
  PinchUpdate update(const TouchFrame& frame,uint16_t actualRange,bool allowed) {
    PinchUpdate result {};
    if (!captured_) {
      if (frame.count<2 && !frame.palm) return result;
      captured_=true;
      startRange_=previewRange_=actualRange;
      moved_=pairBroken_=false;
      valid_=allowed && frame.count==2 && !frame.palm;
      if (valid_) {
        first_=frame.contacts[0].id; second_=frame.contacts[1].id;
        startSpan_=span(frame);
        valid_=startSpan_>=40;
      }
    }
    result.consumed=true;
    if (!allowed || actualRange!=startRange_ || frame.palm || frame.count>2) valid_=false;
    if (!frame.count) {
      result.commit=valid_ && previewRange_!=startRange_;
      result.rangeNm=previewRange_;
      captured_=valid_=false;
      return result;
    }
    if (frame.count==1) { pairBroken_=true; return result; }
    if (!valid_) return result;
    if (pairBroken_ || !samePair(frame)) { valid_=false; return result; }
    const float currentSpan=span(frame);
    if (!moved_ && std::fabs(currentSpan-startSpan_)<std::max(8.0f,startSpan_*0.08f)) return result;
    moved_=true;
    const float requested=std::max(5.0f,std::min(320.0f,startRange_*startSpan_/std::max(20.0f,currentSpan)));
    const uint16_t candidate=static_cast<uint16_t>((requested+2.5f)/5)*5;
    // A small hysteresis prevents flicker around 5 NM boundaries.
    if (candidate>previewRange_ && requested<previewRange_+3) return result;
    if (candidate<previewRange_ && requested>previewRange_-3) return result;
    previewRange_=candidate;
    return result;
  }
 private:
  static float span(const TouchFrame& frame) {
    const float dx=static_cast<int>(frame.contacts[0].point.x)-frame.contacts[1].point.x;
    const float dy=static_cast<int>(frame.contacts[0].point.y)-frame.contacts[1].point.y;
    return std::sqrt(dx*dx+dy*dy);
  }
  bool samePair(const TouchFrame& frame) const {
    return (frame.contacts[0].id==first_ && frame.contacts[1].id==second_) ||
           (frame.contacts[0].id==second_ && frame.contacts[1].id==first_);
  }
  bool captured_ {}, valid_ {}, moved_ {}, pairBroken_ {};
  uint8_t first_ {}, second_ {};
  uint16_t startRange_ {}, previewRange_ {};
  float startSpan_ {};
};
}  // namespace micro_radar
