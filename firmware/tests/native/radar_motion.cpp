#include <algorithm>
using std::min;
using std::max;
#include "radar/RadarEngine.h"
#include <cassert>
#include <cmath>
#include <string>
uint32_t fakeNow = 1000;
FakeSerial Serial;
using namespace micro_radar;

Aircraft report(double eastNm) {
  Aircraft ac;
  ac.icao24 = "ABC123";
  ac.latitude = {0.0, FieldState::ProviderSupplied};
  ac.longitude = {geo::radToDeg(eastNm / geo::kEarthRadiusNm), FieldState::ProviderSupplied};
  ac.distanceNm = eastNm;
  ac.groundSpeedKt = {360.0, FieldState::ProviderSupplied};
  ac.trackDeg = {90.0, FieldState::ProviderSupplied};
  ac.lastReceivedMs = {fakeNow, FieldState::ProviderSupplied};
  return ac;
}
double position(RadarEngine& radar, uint32_t time) {
  fakeNow = time;
  radar.animate(time);
  return radar.snapshotVisibleAircraft()[0].renderX;
}
int main(int argc, char** argv) {
  assert(argc == 2);
  const std::string scenario = argv[1];
  RadarEngine radar;
  AppConfig cfg;
  cfg.homeLat = cfg.homeLon = 0;
  cfg.rangeNm = 40;
  radar.configure(cfg);
  radar.ingest({report(1)});
  fakeNow = 1100;
  radar.ingest({report(1)});
  if (scenario == "late_tick") {
    position(radar, 7000);
    fakeNow = 7100;
    radar.ingest({report(1.5)});
    const double before = radar.snapshotVisibleAircraft()[0].renderX;
    // UI time was captured before a concurrent provider acquired the mutex.
    position(radar, 7099);
    assert(fabs(radar.snapshotVisibleAircraft()[0].renderX - before) < 1e-9);
    assert(radar.snapshotVisibleAircraft()[0].interpolationDurationMs != 0);
  } else if (scenario == "return_motion") {
    position(radar, 7000);
    double previous = position(radar, 7050);
    // Animation continues during setup/details; a delayed fix arrives meanwhile.
    fakeNow = 7100;
    radar.ingest({report(1.0)});
    for (uint32_t t = 7100; t <= 20000; t += 100) {
      if (t == 10100 || t == 15100) {
        radar.clearSelection(); // Same action as dismissing the detail page.
        radar.ingest({report(1.0)}); // Cached/unchanged position.
      }
      const double current = position(radar, t);
      assert(current + 1e-8 >= previous);
      previous = current;
    }
  } else if (scenario == "missed_report") {
    position(radar, 7000);
    fakeNow = 7100;
    radar.ingest({report(1.7)});
    position(radar, 13000);
    const double before = position(radar, 13100);
    fakeNow = 13200;
    radar.ingest({});
    assert(radar.snapshotVisibleAircraft()[0].renderX + 1e-8 >= before);
  } else if (scenario == "turn_and_scope") {
    position(radar, 7000);
    fakeNow = 7100;
    auto turning = report(1.5);
    turning.trackDeg.value = 270;
    radar.ingest({turning});
    double previous = position(radar, 7100);
    for (uint32_t t = 7200; t < 15000; t += 100) {
      const double current = position(radar, t);
      assert(current <= previous + 1e-8);
      previous = current;
    }
    radar.setRange(80);
    const auto ac = radar.snapshotVisibleAircraft()[0];
    assert(fabs(ac.renderX - 1.5 * 232 / 80) < 1e-6);
  } else { assert(false); }
}
