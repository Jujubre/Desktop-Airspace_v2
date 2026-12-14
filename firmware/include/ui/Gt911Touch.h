#pragma once
#include "TouchGesture.h"
#include <stddef.h>
#include <stdint.h>

namespace micro_radar {
struct TouchContact { uint8_t id {}; TouchPoint point {}; };
struct TouchFrame {
  uint8_t count {};
  bool palm {};
  TouchContact contacts[5] {};
};
// Records start at 0x814F: ID, X low/high, Y low/high, size low/high, reserved.
inline bool decodeGt911Frame(uint8_t status,const uint8_t* bytes,size_t size,TouchFrame* out) {
  if (!out || !(status&0x80)) return false;
  TouchFrame frame {};
  frame.count=status&0x0F;
  frame.palm=(status&0x40)!=0;
  if (frame.count>5 || size<frame.count*8U || (frame.count && !bytes)) return false;
  for (uint8_t i=0;i<frame.count;++i) {
    const uint8_t* p=bytes+i*8;
    frame.contacts[i].id=p[0]&0x0F;
    frame.contacts[i].point={static_cast<uint16_t>(p[1]|(p[2]<<8)),static_cast<uint16_t>(p[3]|(p[4]<<8))};
    if (frame.contacts[i].point.x>=480 || frame.contacts[i].point.y>=480) return false;
    for (uint8_t j=0;j<i;++j) if (frame.contacts[i].id==frame.contacts[j].id) return false;
  }
  *out=frame;
  return true;
}
inline bool prepareGt911TwoContacts(uint8_t* config,size_t length) {
  // 0x8047..0x80FE data, 0x80FF checksum, 0x8100 fresh flag.
  if (!config || length!=186 || (config[5]&0x0F)!=1) return false;
  uint8_t sum=0;
  for (unsigned i=0;i<185;++i) sum+=config[i];
  if (sum) return false;
  config[5]=(config[5]&0xF0)|2;
  sum=0;
  for (unsigned i=0;i<184;++i) sum+=config[i];
  config[184]=static_cast<uint8_t>(0U-sum);
  config[185]=1;
  return true;
}
}  // namespace micro_radar
