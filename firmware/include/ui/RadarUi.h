#pragma once

#include "config/Config.h"
#include "map/MapPackage.h"
#include "network/WifiSetup.h"
#include "radar/RadarEngine.h"
#include "weather/WeatherService.h"
#include "briefing/BriefingService.h"
#include "ui/PinchZoom.h"

namespace micro_radar {

class RadarUi {
 public:
  bool begin(RadarEngine* radar, ConfigManager* config, MapPackageManager* maps, WifiSetup* wifi, WeatherService* weather, BriefingService* briefing);
  void tick();
  void invalidate();
  void openSetup();

 private:
  void handleTouch(uint32_t now);
  void persistRadarConfig();
  bool touchInDetailDismiss(uint16_t x, uint16_t y) const;
  bool openAircraftDetailAt(uint16_t x, uint16_t y, uint32_t now);

  RadarEngine* radar_ {nullptr};
  ConfigManager* config_ {nullptr};
  MapPackageManager* maps_ {nullptr};
  WifiSetup* wifi_ {nullptr};
  WeatherService* weather_ {nullptr};
  BriefingService* briefing_ {nullptr};
  BriefingSnapshot* briefingSnapshot_ {nullptr};
  uint32_t lastBriefingSnapshotMs_ {};
  double lastBriefingLat_ {999},lastBriefingLon_ {999};
  bool briefingOpen_ {}, briefingRaw_ {};
  uint8_t briefingType_ {}, briefingPage_ {}, briefingSelected_ {};
  char briefingSelectedId_[40] {};
  bool weatherOpen_ {false};
  uint8_t weatherView_ {0};
  uint8_t weatherPage_ {0};
  uint32_t lastFrameMs_ {0};
  uint32_t lastTouchPollMs_ {0};
  uint32_t touchDownMs_ {0};
  uint32_t lastTouchActionMs_ {0};
  uint32_t lastTapMs_ {0};
  uint16_t touchStartX_ {0};
  uint16_t touchStartY_ {0};
  uint16_t lastTouchX_ {0};
  uint16_t lastTouchY_ {0};
  String selectedIcao_;
  PinchZoom pinch_;
  bool forceStateRefresh_ {false};
  bool dragConsumed_ {false};
  bool touchWasDown_ {false};
  bool touchStartedOnRangeLabel_ {false};
  bool detailOpen_ {false};
  bool setupOpen_ {false};
  bool touchMoved_ {false};
};

}  // namespace micro_radar
