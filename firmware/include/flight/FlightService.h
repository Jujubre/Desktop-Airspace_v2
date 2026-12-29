#pragma once
#include "FlightTrack.h"
#include "AirframesDecode.h"
#include "FlightSession.h"
#include "config/Config.h"
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <Preferences.h>

namespace micro_radar {
class FlightService {
 public:
  void begin(ConfigManager* config);
  // Called only by the flight network task, including while offline.
  bool due(uint32_t now);
  void refresh();
  void snapshot(flight::Snapshot* output) const;
 private:
  void publish(const flight::Snapshot& data);
  void refreshFallback();
  void restoreSession();
  bool saveSession();
  ConfigManager* config_ {nullptr};
  mutable SemaphoreHandle_t mutex_ {nullptr};
  flight::Snapshot data_ {}, work_ {};
  flight::AirframesSchedule airframes_;
  Preferences budgetStore_;
  bool budgetStoreReady_ {};
  uint32_t fallbackNextAt_ {}, adsbFiNextAt_ {}, nextLookup_ {};
  bool fallbackDue(uint32_t epoch) const {
    return epoch>=nextLookup_ && (epoch>=fallbackNextAt_ || epoch>=adsbFiNextAt_);
  }
  bool routeAttempted_ {};
  String savedSession_;
  uint32_t arrivalCheckAt_ {};
};
}
