#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

namespace micro_radar {
// Echo one question, omitting optional EDNS records and their advertised payload size.
inline size_t portalReply(const uint8_t* query, size_t size, const uint8_t* ip, uint8_t* reply) {
  if (size < 17 || (query[2] & 0xf8) || query[4] || query[5] != 1) return 0;
  size_t end = 12;
  while (end < size && query[end]) {
    if (query[end] > 63) return 0;
    end += 1 + query[end];
  }
  if (end > 266 || end + 5 > size || query[end+3] || query[end+4] != 1) return 0;
  const bool ipv4 = query[end+1] == 0 && query[end+2] == 1;
  end += 5;
  memcpy(reply, query, end);
  reply[2] = 0x84 | (query[2] & 1);
  reply[3] = 0;
  memset(reply + 6, 0, 6);
  if (!ipv4) return end;
  reply[7] = 1;
  const uint8_t answer[] = {0xc0,12, 0,1, 0,1, 0,0,0,0, 0,4};
  memcpy(reply + end, answer, sizeof(answer));
  memcpy(reply + end + sizeof(answer), ip, 4);
  return end + sizeof(answer) + 4;
}
}
