#pragma once
#include <stddef.h>
#include <stdint.h>

namespace micro_radar { namespace operator_names {
struct OwnerName { uint64_t fingerprint; const char* name; };
struct AircraftOwner { uint32_t modeS; uint16_t owner; };
#include "CanadianOperatorNames.inc"

// Public feeds sometimes replace accented letters with spaces or drop them.
// Match the entire remaining name AND the aircraft against registry evidence.
inline uint64_t fingerprint(const char* source) {
  uint64_t result = 14695981039346656037ULL;
  for (const auto* p = reinterpret_cast<const unsigned char*>(source); p && *p; ++p) {
    unsigned char c = *p;
    if (c >= 'a' && c <= 'z') c -= 32;
    if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) result = (result ^ c) * 1099511628211ULL;
  }
  return result;
}
inline unsigned char nextAscii(const char*& text) {
  while (*text) {
    unsigned char c = static_cast<unsigned char>(*text++);
    if (c >= 'a' && c <= 'z') c -= 32;
    if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) return c;
  }
  return 0;
}
inline bool sameName(const char* first, const char* second) {
  while (true) {
    const auto a = nextAscii(first), b = nextAscii(second);
    if (a != b) return false;
    if (!a) return true;
  }
}
inline const char* restore(const char* icao, const char* source) {
  if (!icao || !source || !source[0]) return source;
  uint32_t modeS = 0;
  for (unsigned i = 0; i < 6; ++i) {
    const char c = icao[i];
    const unsigned nibble = c >= '0' && c <= '9' ? c - '0' :
                            c >= 'a' && c <= 'f' ? c - 'a' + 10 :
                            c >= 'A' && c <= 'F' ? c - 'A' + 10 : 16;
    if (nibble > 15) return source;
    modeS = (modeS << 4) | nibble;
  }
  if (icao[6]) return source;
  const size_t count = sizeof(kAircraft) / sizeof(kAircraft[0]);
  size_t lo = 0, hi = count;
  while (lo < hi) {
    const size_t mid = lo + (hi - lo) / 2;
    if (kAircraft[mid].modeS < modeS) lo = mid + 1; else hi = mid;
  }
  if (lo == count || kAircraft[lo].modeS != modeS) return source;
  const uint64_t key = fingerprint(source);
  for (; lo < count && kAircraft[lo].modeS == modeS; ++lo) {
    const auto& owner = kNames[kAircraft[lo].owner];
    if (owner.fingerprint == key && sameName(source, owner.name)) return owner.name;
  }
  return source;
}
} }
