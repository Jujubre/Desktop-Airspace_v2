#pragma once
#include "WeatherData.h"
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
namespace micro_radar {
class WeatherService {
 public:
  void begin();
  bool due(double lat,double lon,uint32_t now);
  void refresh(double lat,double lon);
  void snapshot(double lat,double lon,WeatherSnapshot* out) const;
 private:
  bool fetch(bool taf,double lat,double lon);
  mutable SemaphoreHandle_t mutex_ {nullptr};
  double latitude_ {999}, longitude_ {999};
  uint32_t lastAttemptMs_ {};
  bool attempted_ {}, lastSucceeded_ {};
  WeatherSnapshot data_ {}, work_ {};
};
}
