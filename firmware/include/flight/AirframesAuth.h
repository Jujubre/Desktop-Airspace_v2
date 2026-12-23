#pragma once
#include <stddef.h>
#include <string.h>

namespace micro_radar { namespace flight {
// Empty is valid for an unconfigured device. Stored values must be safe as a
// single HTTP header, without embedded whitespace or control characters.
inline bool validAirframesApiKey(const char* key) {
  size_t size=0;
  for (; *key; ++key) {
    const unsigned char ch=static_cast<unsigned char>(*key);
    if (++size>512 || ch<33 || ch>126) return false;
  }
  return true;
}

template <typename Http>
inline bool authenticateAirframesRequest(Http& http,const char* url,const char* key) {
  constexpr char origin[]="https://api.airframes.io/";
  if (strncmp(url,origin,sizeof(origin)-1)) return true;
  if (!key[0] || !validAirframesApiKey(key)) return false;
  http.addHeader("X-API-Key",key);
  return true;
}
} }
