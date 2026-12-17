#include <stdint.h>
#include <cassert>
#define PROGMEM
#include "../../../firmware_smoke/AircraftSprite.inc"
#include "../fixtures/aircraft_sprite_hashes.h"
int main() {
  for (unsigned type = 0; type < 7; ++type) {
    const auto& sprite = kAircraftSprites[type];
    for (unsigned rotation = 0; rotation < 16; ++rotation) {
      uint32_t hash = 2166136261U;
      for (unsigned y = 0; y < sprite.h; ++y) {
        const auto& row = sprite.rows[rotation * sprite.h + y];
        assert(row.first + row.count <= sprite.w);
        for (unsigned x = 0; x < sprite.w; ++x) {
          uint16_t color = 0;
          uint8_t alpha = 0;
          if (x >= row.first && x < row.first + row.count) {
            const unsigned index = row.offset + x - row.first;
            alpha = sprite.alpha[index];
            if (alpha) color = sprite.rgb[index];
          }
          hash = (hash ^ (color & 255)) * 16777619U;
          hash = (hash ^ (color >> 8)) * 16777619U;
          hash = (hash ^ alpha) * 16777619U;
        }
      }
      assert(hash == kOriginalSpriteHashes[type][rotation]);
    }
  }
}
