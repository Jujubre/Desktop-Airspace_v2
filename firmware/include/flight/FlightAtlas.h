#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>

namespace micro_radar { namespace flight {
constexpr size_t kAtlasWidth=1024,kAtlasHeight=512;
constexpr size_t kAtlasBytes=16+512+kAtlasWidth*kAtlasHeight;
constexpr const char* kAtlasPath="/flight-atlas.bin";
inline uint32_t atlasCrc(const uint8_t* p,size_t length,void (*cooperate)()=nullptr) {
  uint32_t crc=0xffffffffU;
  for(size_t i=0;i<length;++i){crc^=p[i];for(unsigned bit=0;bit<8;++bit)crc=(crc>>1)^(0xedb88320U&static_cast<uint32_t>(-static_cast<int32_t>(crc&1)));if(cooperate && (i&4095)==4095)cooperate();}
  return ~crc;
}
inline uint32_t atlasU32(const uint8_t* p) { return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24); }
struct AtlasColor { float red,green,blue; };
struct AtlasChannels { uint32_t red,green,blue; };
struct Atlas {
  const uint8_t* palette=nullptr;
  const uint8_t* pixels=nullptr;
  bool open(const uint8_t* data,size_t length,void (*cooperate)()=nullptr) {
    palette=pixels=nullptr;
    if(!data || length!=kAtlasBytes || memcmp(data,"MRATLAS1",8) ||
       data[8]!=0 || data[9]!=4 || data[10]!=0 || data[11]!=2 ||
       atlasU32(data+12)!=atlasCrc(data+16,length-16,cooperate))return false;
    palette=data+16;pixels=data+528;return true;
  }
  bool ready() const { return pixels!=nullptr; }
  uint16_t cell(int x,int y) const {
    x=(x%1024+1024)%1024;y=y<0?0:y>511?511:y;
    const auto p=palette+pixels[y*1024+x]*2;
    return uint16_t(p[0])|(uint16_t(p[1])<<8);
  }
  AtlasChannels sampleFixed(uint16_t u,uint16_t v) const {
    const unsigned x=(u>>4)&1023,y=v>>4,tx=u&15,ty=v&15;
    const uint16_t colors[]={cell(x,y),cell(x+1,y),cell(x,y+1),cell(x+1,y+1)};
    const unsigned weight[]={(16-tx)*(16-ty),tx*(16-ty),(16-tx)*ty,tx*ty};
    unsigned red=0,green=0,blue=0;
    for(unsigned i=0;i<4;++i){red+=((colors[i]>>11)&31)*weight[i];green+=((colors[i]>>5)&63)*weight[i];blue+=(colors[i]&31)*weight[i];}
    return {red,green,blue}; // RGB565 channels with eight fractional bits.
  }
  AtlasColor sample(float latitude,float longitude) const {
    const float u=(longitude+180)*(1024.f/360)-.5f,v=(90-latitude)*(512.f/180)-.5f;
    const int x=floorf(u),y=floorf(v);const float tx=u-x,ty=v-y;
    const uint16_t colors[]={cell(x,y),cell(x+1,y),cell(x,y+1),cell(x+1,y+1)};
    const float weight[]={(1-tx)*(1-ty),tx*(1-ty),(1-tx)*ty,tx*ty};
    AtlasColor result {};
    for(unsigned i=0;i<4;++i){result.red+=((colors[i]>>11)&31)*weight[i]*(255.f/31);result.green+=((colors[i]>>5)&63)*weight[i]*(255.f/63);result.blue+=(colors[i]&31)*weight[i]*(255.f/31);}
    return result;
  }
};
} }
