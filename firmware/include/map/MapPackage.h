#pragma once

#include <Arduino.h>
#include <vector>

#include "config/Config.h"
#include "geo/Geo.h"

namespace micro_radar {

struct MapPackageManifest {
  String packageId;
  String version;
  double centerLat {0};
  double centerLon {0};
  uint16_t radiusNm {0};
  String checksumSha256;
  String attribution;
};

struct MapLineSegment {
  geo::Location a;
  geo::Location b;
  uint8_t kind {0};
  MapLineSegment() = default;
  MapLineSegment(geo::Location start, geo::Location end, uint8_t segmentKind) : a(start), b(end), kind(segmentKind) {}
};

struct ProjectedMapSegment {
  int16_t x0 {0};
  int16_t y0 {0};
  int16_t x1 {0};
  int16_t y1 {0};
  uint8_t kind {0};
  ProjectedMapSegment() = default;
  ProjectedMapSegment(int16_t startX, int16_t startY, int16_t endX, int16_t endY, uint8_t segmentKind)
      : x0(startX), y0(startY), x1(endX), y1(endY), kind(segmentKind) {}
};

struct MapPoint {
  geo::Location location;
  uint8_t kind {0};
  String code;
  MapPoint() = default;
  MapPoint(geo::Location pointLocation, uint8_t pointKind, String pointCode = "") : location(pointLocation), kind(pointKind), code(pointCode) {}
};

struct ProjectedMapPoint {
  int16_t x {0};
  int16_t y {0};
  uint8_t kind {0};
  String code;
  ProjectedMapPoint() = default;
  ProjectedMapPoint(int16_t pointX, int16_t pointY, uint8_t pointKind, String pointCode = "") : x(pointX), y(pointY), kind(pointKind), code(pointCode) {}
};

struct MapRasterView {
  const uint16_t* pixels {nullptr};
  uint32_t hash {0};
  uint16_t rangeNm {0};
};

class MapPackageManager {
 public:
  bool begin();
  void lockRaster() const;
  void unlockRaster() const;
  uint32_t visualRevision() const { return visualRevision_; }
  // The caller keeps a raster read guard for the complete render frame.
  MapRasterView rasterForLocation(double lat,double lon,MapStyle style) const;
  bool hasActivePackage() const;
  bool validatePackage(const String& manifestJson, const String& payloadPath, String* error);
  bool activateValidatedPackage(const String& packageId);
  bool retryDownloadForLocation(double centerLat, double centerLon, uint16_t radiusNm);
  bool retryDownloadForLocation(double centerLat, double centerLon, uint16_t radiusNm, const String& geoapifyApiKey, MapStyle style);
  bool ensureLocalSeedForLocation(double centerLat, double centerLon, uint16_t radiusNm);
  bool hasRasterBackground() const;
  const uint16_t* rasterBackground() const;
  uint32_t rasterBackgroundHash() const;
  bool isRefreshing() const;
  void setRefreshing(bool refreshing);
  size_t pointCount() const;
  bool refreshAirportPointsForLocation(double centerLat, double centerLon, uint16_t radiusNm, const String& geoapifyApiKey);
  bool isCurrentForLocation(double centerLat, double centerLon, uint16_t radiusNm) const;
  bool isCurrentForLocation(double centerLat, double centerLon, uint16_t radiusNm, MapStyle style) const;
  String statusText() const;
  std::vector<ProjectedMapSegment> projectSegments(geo::Location origin, uint16_t rangeNm, size_t maxSegments) const;
  std::vector<ProjectedMapPoint> projectPoints(geo::Location origin, uint16_t rangeNm, size_t maxPoints) const;
  String statusJson() const;

 private:
  bool loadActivePackage();
  bool loadRasterCache();
  bool saveRasterCache();
  bool saveActivePackage(double centerLat, double centerLon, uint16_t radiusNm);
  bool fetchStaticRasterMap(double centerLat, double centerLon, uint16_t radiusNm, const String& geoapifyApiKey, MapStyle style);
  bool fetchGeoapifyAirports(double centerLat, double centerLon, uint16_t radiusNm, const String& geoapifyApiKey, std::vector<MapPoint>* result);
  void loadEastMedSeedIfApplicable(double centerLat, double centerLon);

  bool active_ {false};
  bool rasterActive_ {false};
  double activeCenterLat_ {999.0};
  double activeCenterLon_ {999.0};
  uint16_t activeRadiusNm_ {0};
  MapStyle activeStyle_ {MapStyle::DarkMatter};
  String status_ {"radar-only: no active package"};
  String packageId_;
  String version_;
  String attribution_;
  uint16_t* rasterBackground_ {nullptr};
  uint16_t* rasterBackBuffer_ {nullptr};
  SemaphoreHandle_t rasterMutex_ {nullptr};
  SemaphoreHandle_t rasterFetchMutex_ {nullptr};
  double rasterCenterLat_ {999.0}, rasterCenterLon_ {999.0};
  uint16_t rasterRangeNm_ {0};
  MapStyle rasterStyle_ {MapStyle::DarkMatter};
  uint32_t rasterHash_ {0};
  uint32_t visualRevision_ {0};
  volatile bool refreshing_ {false};
  std::vector<MapLineSegment> segments_;
  std::vector<MapPoint> points_;
};

class MapRasterReadGuard {
 public:
  explicit MapRasterReadGuard(const MapPackageManager* maps) : maps_(maps) { if (maps_) maps_->lockRaster(); }
  ~MapRasterReadGuard() { if (maps_) maps_->unlockRaster(); }
  MapRasterReadGuard(const MapRasterReadGuard&)=delete;
  MapRasterReadGuard& operator=(const MapRasterReadGuard&)=delete;
 private:
  const MapPackageManager* maps_;
};

}  // namespace micro_radar
