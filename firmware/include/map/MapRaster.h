#pragma once

#include <math.h>
#include <stddef.h>
#include <stdint.h>

namespace micro_radar {
namespace map_raster {
constexpr unsigned kDisplaySize = 480;
constexpr unsigned kMargin = 48;
constexpr unsigned kSourceSize = kDisplaySize + 2 * kMargin;

inline size_t sourceIndex(unsigned x, unsigned y) {
  return static_cast<size_t>(y + kMargin) * kSourceSize + x + kMargin;
}

inline double zoomForRange(double latitude, uint16_t radiusNm) {
  // Match the radar's 232 px radius. Overscan changes the image bounds, not
  // metres per pixel, so cropping cannot shift/zoom the map under the aircraft.
  const double metresPerPixel = (radiusNm ? radiusNm : 5) * 1852.0 / 232.0;
  const double clampedLat = fmax(-85.0, fmin(85.0, latitude));
  const double atZoomZero = 156543.03392 * cos(clampedLat * 3.14159265358979323846 / 180.0);
  return fmax(0.0, fmin(18.0, log(atZoomZero / metresPerPixel) / log(2.0)));
}
}  // namespace map_raster
}  // namespace micro_radar
