#pragma once
#include "BriefingData.h"
#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
namespace micro_radar {
class BriefingService {
 public:
  void begin();
  bool ready() const { return data_ && work_; }
  bool due(double lat,double lon,uint32_t now);
  void refresh(double lat,double lon);
  void snapshot(double lat,double lon,BriefingSnapshot* out) const;
  String statusJson(double lat,double lon) const;
 private:
  bool fetch(bool sigmet,double lat,double lon,uint32_t& epoch);
  mutable SemaphoreHandle_t mutex_ {nullptr};
  BriefingSnapshot* data_ {nullptr};
  BriefingProduct* work_ {nullptr};
  double latitude_ {999},longitude_ {999};
  uint32_t lastAttemptMs_[2] {};
  uint8_t next_ {};
};
}
