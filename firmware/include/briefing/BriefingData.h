#pragma once
#include <stdint.h>
namespace micro_radar {
constexpr uint8_t kBriefingReportLimit=8;
constexpr uint16_t kBriefingRadiusNm=150;
constexpr uint32_t kPirepLookbackSeconds=6*3600;
enum class BriefingHazard : uint8_t { Other, Turbulence, Icing, Thunderstorm, MountainWave, Dust, Sand, Cyclone, Ash };
struct BriefingReport {
  char id[40] {}, title[32] {}, detail[72] {}, altitude[32] {}, raw[1024] {};
  uint32_t observedAt {}, from {}, to {};
  float distanceNm {}, bearingDeg {};
  BriefingHazard hazard {};
  uint8_t severity {};
  bool urgent {}, inside {}, truncated {};
};
struct BriefingProduct {
  BriefingReport reports[kBriefingReportLimit] {};
  uint32_t checkedAt {};
  uint16_t total {}, skipped {};
  uint8_t count {};
  bool attempted {}, fetched {}, failed {}, loading {}, limited {};
};
struct BriefingSnapshot {
  BriefingProduct pireps {}, sigmets {};
  uint32_t referenceEpoch {}, receivedMs {}, revision {};
};
} // namespace micro_radar
