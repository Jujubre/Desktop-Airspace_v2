#pragma once
#include <stddef.h>
#include <stdint.h>
#include <math.h>

namespace micro_radar { namespace map_cache {
constexpr uint32_t kMagic = 0x4D524331; // MRC1, device-local decoded map cache.
constexpr uint16_t kSize = 480;
constexpr size_t kPixels = kSize * kSize;
constexpr uint8_t kMaxPoints = 24;
struct Point {
  double lat, lon;
  char code[6];
  uint8_t kind;
};
struct Header {
  uint32_t magic, version;
  double lat, lon;
  uint16_t range, width, height;
  uint8_t style, pointCount;
  Point points[kMaxPoints];
  uint32_t checksum;
};
inline uint32_t hash(const void* data, size_t length, uint32_t value = 2166136261UL) {
  const auto* bytes = static_cast<const uint8_t*>(data);
  for (size_t i = 0; i < length; ++i) value = (value ^ bytes[i]) * 16777619UL;
  return value;
}
inline uint32_t checksum(const Header& header, const uint16_t* pixels) {
  return hash(pixels, kPixels * sizeof(uint16_t), hash(&header, offsetof(Header, checksum)));
}
inline bool coordinates(double lat, double lon) {
  return isfinite(lat) && isfinite(lon) && lat >= -90 && lat <= 90 && lon >= -180 && lon <= 180;
}
inline bool valid(const Header& h, size_t fileSize) {
  if (h.magic != kMagic || h.version != 1 || h.width != kSize || h.height != kSize ||
      !h.range || h.range > 1000 || h.style > 3 || h.pointCount > kMaxPoints ||
      !coordinates(h.lat, h.lon) || fileSize != sizeof(Header) + kPixels * sizeof(uint16_t)) return false;
  for (uint8_t i = 0; i < h.pointCount; ++i) {
    if (!coordinates(h.points[i].lat, h.points[i].lon) || h.points[i].code[5]) return false;
  }
  return true;
}
template<class Writer, class Pause>
bool writeCooperatively(Writer& file, const void* data, size_t length, Pause pause) {
  const auto* bytes = static_cast<const uint8_t*>(data);
  while (length) {
    const size_t count = length < 4096 ? length : 4096;
    if (file.write(bytes, count) != count) return false;
    bytes += count;
    length -= count;
    pause(); // Release the filesystem lock and let async TCP feed its watchdog.
  }
  return true;
}
} }
