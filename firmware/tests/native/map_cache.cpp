#include "map/MapRasterCache.h"
#include <cassert>
#include <cstring>
#include <limits>
#include <string>
#include <vector>
using namespace micro_radar::map_cache;
int main(int argc, char** argv) {
  assert(argc == 2);
  const std::string scenario = argv[1];
  Header header {};
  header.magic = kMagic; header.version = 1;
  header.lat = 45.5; header.lon = -73.6;
  header.range = 25; header.style = 0;
  header.width = header.height = kSize;
  header.pointCount = 1;
  header.points[0].lat = 45.4; header.points[0].lon = -73.7;
  strcpy(header.points[0].code, "CYUL");
  std::vector<uint16_t> pixels(kPixels);
  for (size_t i = 0; i < pixels.size(); ++i) pixels[i] = static_cast<uint16_t>(i);
  header.checksum = checksum(header, pixels.data());
  const size_t fileSize = sizeof(header) + pixels.size() * sizeof(uint16_t);
  if (scenario == "roundtrip") {
    std::vector<uint8_t> bytes(fileSize);
    memcpy(bytes.data(), &header, sizeof(header));
    memcpy(bytes.data() + sizeof(header), pixels.data(), pixels.size() * sizeof(uint16_t));
    Header restored {};
    memcpy(&restored, bytes.data(), sizeof(restored));
    std::vector<uint16_t> image(kPixels);
    memcpy(image.data(), bytes.data() + sizeof(header), image.size() * sizeof(uint16_t));
    assert(valid(restored, bytes.size()));
    assert(checksum(restored, image.data()) == restored.checksum);
    assert(image == pixels && std::string(restored.points[0].code) == "CYUL");
    assert(restored.lat == header.lat && restored.lon == header.lon && restored.range == 25);
  } else if (scenario == "corruption") {
    pixels[kPixels / 2] ^= 1;
    assert(checksum(header, pixels.data()) != header.checksum);
    pixels[kPixels / 2] ^= 1;
    header.range = 50;
    assert(checksum(header, pixels.data()) != header.checksum); // Wrong zoom is rejected too.
  } else if (scenario == "metadata") {
    for (int test = 0; test < 8; ++test) {
      Header bad = header;
      switch (test) {
        case 0: bad.magic = 0; break;
        case 1: bad.version = 2; break;
        case 2: bad.width = 576; break;
        case 3: bad.range = 0; break;
        case 4: bad.lat = std::numeric_limits<double>::quiet_NaN(); break;
        case 5: bad.style = 4; break;
        case 6: bad.pointCount = 25; break;
        case 7: memset(bad.points[0].code, 'X', 6); break;
      }
      assert(!valid(bad, fileSize));
    }
  } else if (scenario == "truncated") {
    assert(!valid(header, 0));
    assert(!valid(header, sizeof(header)));
    assert(!valid(header, fileSize - 1));
    assert(!valid(header, fileSize + 1));
  } else assert(false);
}
