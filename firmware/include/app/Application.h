#pragma once
#include <atomic>

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include "config/Config.h"
#include "map/MapPackage.h"
#include "network/WifiSetup.h"
#include "providers/ProviderManager.h"
#include "radar/RadarEngine.h"
#include "ui/RadarUi.h"
#include "web/WebServerApp.h"
#include "weather/WeatherService.h"
#include "flight/FlightService.h"
#include "flight/RemoteControlService.h"
#include "briefing/BriefingService.h"

namespace micro_radar {

class Application {
 public:
  void begin();
  void loop();

 private:
  static void providerTaskEntry(void* arg);
  static void mapTaskEntry(void* arg);
  static void enrichmentTaskEntry(void* arg);
  static void weatherTaskEntry(void* arg);
  static void flightTaskEntry(void* arg);
  void flightTask();
  void weatherTask();
  void providerTask();
  void mapTask();
  void enrichmentTask();

  ConfigManager config_;
  RadarEngine radar_;
  ProviderManager providers_;
  MapPackageManager maps_;
  RadarUi ui_;
  WebServerApp web_;
  WifiSetup wifi_;
  WeatherService weather_;
  FlightService flight_;
  RemoteControlService remote_;
  BriefingService briefing_;
  uint32_t lastWifiConfigCheckMs_ {0};
  TaskHandle_t providerTaskHandle_ {nullptr};
  TaskHandle_t mapTaskHandle_ {nullptr};
  TaskHandle_t enrichmentTaskHandle_ {nullptr};
  TaskHandle_t weatherTaskHandle_ {nullptr};
  std::atomic<bool> routeLookupWaiting_ {false};
  SemaphoreHandle_t networkMutex_ {nullptr};
};

}  // namespace micro_radar
