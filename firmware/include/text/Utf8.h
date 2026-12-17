#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace micro_radar { namespace text {

// Decode scalars rather than treating each UTF-8 byte as a separate glyph.
inline uint32_t next(const char*& text) {
  const uint8_t first = static_cast<uint8_t>(*text++);
  if (first < 0x80) return first;
  const unsigned count = first >= 0xC2 && first <= 0xDF ? 1 :
                         first >= 0xE0 && first <= 0xEF ? 2 :
                         first >= 0xF0 && first <= 0xF4 ? 3 : 0;
  if (!count) return '?';
  uint32_t value = first & (0x7F >> count);
  for (unsigned i = 0; i < count; ++i) {
    const uint8_t byte = static_cast<uint8_t>(text[i]);
    if ((byte & 0xC0) != 0x80) return '?';
    value = (value << 6) | (byte & 0x3F);
  }
  text += count;
  if ((count == 1 && value < 0x80) || (count == 2 && value < 0x800) ||
      (count == 3 && value < 0x10000) || value > 0x10FFFF ||
      (value >= 0xD800 && value <= 0xDFFF)) return '?';
  return value;
}

inline void copy(char* out, size_t capacity, const char* source) {
  if (!out || !capacity) return;
  const char* cursor = source;
  size_t length = 0;
  while (*cursor) {
    const char* start = cursor;
    next(cursor);
    const size_t bytes = cursor - start;
    if (length + bytes >= capacity) break;
    memcpy(out + length, start, bytes);
    length += bytes;
  }
  out[length] = 0;
}

enum Accent : uint8_t { None, Grave, Acute, Circumflex, Tilde, Diaeresis, Ring, Cedilla };
struct Glyph { uint32_t base; Accent accent; };

inline Glyph glyph(uint32_t code) {
  if (code >= 'a' && code <= 'z') code -= 32;
  if (code >= 0xE0 && code <= 0xFE && code != 0xF7) code -= 32;
  switch (code) {
    case 0xC0: return {'A', Grave}; case 0xC1: return {'A', Acute};
    case 0xC2: return {'A', Circumflex}; case 0xC3: return {'A', Tilde};
    case 0xC4: return {'A', Diaeresis}; case 0xC5: return {'A', Ring};
    case 0xC7: return {'C', Cedilla};
    case 0xC8: return {'E', Grave}; case 0xC9: return {'E', Acute};
    case 0xCA: return {'E', Circumflex}; case 0xCB: return {'E', Diaeresis};
    case 0xCC: return {'I', Grave}; case 0xCD: return {'I', Acute};
    case 0xCE: return {'I', Circumflex}; case 0xCF: return {'I', Diaeresis};
    case 0xD1: return {'N', Tilde};
    case 0xD2: return {'O', Grave}; case 0xD3: return {'O', Acute};
    case 0xD4: return {'O', Circumflex}; case 0xD5: return {'O', Tilde};
    case 0xD6: return {'O', Diaeresis};
    case 0xD9: return {'U', Grave}; case 0xDA: return {'U', Acute};
    case 0xDB: return {'U', Circumflex}; case 0xDC: return {'U', Diaeresis};
    case 0xDD: return {'Y', Acute}; case 0xFF: case 0x178: return {'Y', Diaeresis};
    case 0x2018: case 0x2019: return {'\'', None};
    case 0x2013: case 0x2014: return {'-', None};
    case 0xA0: return {' ', None};
    default: return {code < 0x80 ? code : static_cast<uint32_t>('?'), None};
  }
}

inline Glyph nextGlyph(const char*& cursor) {
  Glyph result = glyph(next(cursor));
  // Also accept decomposed accents (e.g. E followed by U+0301).
  if (*cursor) {
    const char* lookahead = cursor;
    const uint32_t code = next(lookahead);
    Accent accent = None;
    switch (code) {
      case 0x300: accent = Grave; break; case 0x301: accent = Acute; break;
      case 0x302: accent = Circumflex; break; case 0x303: accent = Tilde; break;
      case 0x308: accent = Diaeresis; break; case 0x30A: accent = Ring; break;
      case 0x327: accent = Cedilla; break;
    }
    if (accent != None) { result.accent = accent; cursor = lookahead; }
  }
  return result;
}

inline uint8_t accentRow(Accent accent, int row) {
  switch (accent) {
    case Grave: return row == -3 ? 0x08 : row == -2 ? 0x04 : 0;
    case Acute: return row == -3 ? 0x02 : row == -2 ? 0x04 : 0;
    case Circumflex: return row == -3 ? 0x04 : row == -2 ? 0x0A : 0;
    case Tilde: return row == -3 ? 0x0D : row == -2 ? 0x16 : 0;
    case Diaeresis: return row == -2 ? 0x0A : 0;
    case Ring: return row == -3 ? 0x04 : row == -2 ? 0x0A : row == -1 ? 0x04 : 0;
    case Cedilla: return row == 7 ? 0x04 : row == 8 ? 0x08 : 0;
    default: return 0;
  }
}

} }  // namespace micro_radar::text
