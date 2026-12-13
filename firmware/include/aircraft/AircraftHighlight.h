#pragma once

#include <ctype.h>
#include <string.h>

namespace micro_radar {

inline bool aircraftIdentifierEquals(const char* wanted, const char* candidate) {
  if (!wanted || !candidate) return false;
  while (*wanted == ' ') ++wanted;
  while (*candidate == ' ') ++candidate;
  size_t wantedLength = strlen(wanted);
  size_t candidateLength = strlen(candidate);
  while (wantedLength && wanted[wantedLength - 1] == ' ') --wantedLength;
  while (candidateLength && candidate[candidateLength - 1] == ' ') --candidateLength;
  if (!wantedLength || wantedLength != candidateLength) return false;
  for (size_t i = 0; i < wantedLength; ++i) {
    if (toupper(static_cast<unsigned char>(wanted[i])) != toupper(static_cast<unsigned char>(candidate[i]))) return false;
  }
  return true;
}

inline bool aircraftMatchesHighlight(const char* wanted, const char* callsign, const char* icao, const char* registration) {
  return aircraftIdentifierEquals(wanted, callsign) || aircraftIdentifierEquals(wanted, icao) ||
         aircraftIdentifierEquals(wanted, registration);
}

}  // namespace micro_radar
