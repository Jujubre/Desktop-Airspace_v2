#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>
#include <initializer_list>

namespace micro_radar { namespace flight {
constexpr size_t kAtlasWidth=1024,kAtlasHeight=512;
constexpr size_t kAtlasBytes=16+512+kAtlasWidth*kAtlasHeight;
constexpr size_t kAtlasHdBytes=528+256*128*20,kAtlasMaxBytes=850000;
inline bool atlasSize(size_t n) { return n==kAtlasBytes || (n>=kAtlasBytes+12 && n<=kAtlasMaxBytes); }
inline int atlasInt(const uint8_t* p) { return int16_t(p[0]|(p[1]<<8)); }
constexpr const char* kAtlasPath="/flight-atlas.bin";
inline uint32_t atlasCrc(const uint8_t* p,size_t length,void (*cooperate)()=nullptr) {
  uint32_t crc=0xffffffffU;
  for(size_t i=0;i<length;++i){crc^=p[i];for(unsigned bit=0;bit<8;++bit)crc=(crc>>1)^(0xedb88320U&static_cast<uint32_t>(-static_cast<int32_t>(crc&1)));if(cooperate && (i&4095)==4095)cooperate();}
  return ~crc;
}
inline uint32_t atlasU32(const uint8_t* p) { return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24); }
struct AtlasColor { float red,green,blue; };
struct AtlasChannels { uint32_t red,green,blue; };
constexpr size_t kReliefBytes=16+2688*1344/8;
constexpr const char* kReliefPath="/flight-relief.bin";
inline bool validRelief(const uint8_t* bytes,size_t size,void (*yieldFn)()=nullptr) {
  return size==kReliefBytes && bytes && !memcmp(bytes,"MRRELIEF",8) &&
      atlasU32(bytes+8)==(2688U|(1344U<<16)) && atlasU32(bytes+12)==atlasCrc(bytes+16,size-16,yieldFn);
}
struct Atlas {
  const uint8_t* relief=nullptr;
  float detail(float latitude,float longitude) const {
    const float u=(longitude+180)*(2688.f/360)-.5f,v=(90-latitude)*(1344.f/180)-.5f;
    const int x=floorf(u),y=floorf(v);
    auto reliefBit=[&](int i,int j) {
      i=(i+2688)%2688;j=j<0?0:j>1343?1343:j;
      return int((relief[j*336+(i>>3)]>>(i&7))&1);
    };
    const float a=u-x,b=v-y;
    const float value=(1-b)*((1-a)*reliefBit(x,y)+a*reliefBit(x+1,y))+b*((1-a)*reliefBit(x,y+1)+a*reliefBit(x+1,y+1));
    return value-(reliefBit(x-1,y)+reliefBit(x+2,y)+reliefBit(x,y-1)+reliefBit(x,y+2))*.25f;
  }
  const uint8_t* palette=nullptr;
  const uint8_t* pixels=nullptr;
  const uint8_t* shores=nullptr;
  const uint8_t* borders=nullptr;
  const uint8_t* towns=nullptr;
  bool detailed=false;
  unsigned townCount=0;
  bool open(const uint8_t* data,size_t length,void (*cooperate)()=nullptr) {
    palette=pixels=shores=borders=towns=nullptr;
    townCount=0;
    detailed=data && length>=kAtlasHdBytes+12 && !memcmp(data,"MRATLAS3",8);
    const size_t base=detailed?kAtlasHdBytes:kAtlasBytes;
    if(!data || !atlasSize(length) || memcmp(data,detailed?"MRATLAS3":length==kAtlasBytes?"MRATLAS1":"MRATLAS2",8) ||
       data[8]!=0 || data[9]!=(detailed?8:4) || data[10]!=0 || data[11]!=(detailed?4:2) ||
       atlasU32(data+12)!=atlasCrc(data+16,length-16,cooperate))return false;
    if(length>base) {
      const uint8_t* sizes=data+base;
      const size_t coast=atlasU32(sizes),border=atlasU32(sizes+4),cities=atlasU32(sizes+8);
      if(coast>length || border>length || cities>length || cities%23 || base+12+coast+border+cities!=length)return false;
      const auto* begin=sizes+12;
      for(size_t bytes:{coast,border}) {
        const auto* end=begin+bytes;
        while(begin<end) {
          if(end-begin<10)return false;
          const int count=atlasInt(begin);
          if(count<2 || count>97 || end-begin<10+4*count)return false;
          begin+=10+4*count;
        }
      }
      for(size_t i=0;i<cities;i+=23)if(begin[i+22])return false;
      shores=sizes+12;borders=shores+coast;towns=begin;townCount=cities/23;
    }
    palette=data+16;pixels=data+528;return true;
  }
  bool ready() const { return pixels!=nullptr; }
  uint16_t cell(int x,int y) const {
    unsigned index;
    if(detailed) {
      x&=2047;y=y<0?0:y>1023?1023:y;
      const auto* tile=pixels+((y>>3)*256+(x>>3))*20;
      const uint8_t packed=tile[4+(y&7)*2+((x&7)>>2)];
      index=tile[(packed>>((x&3)*2))&3];
    } else {
      x&=1023;y=y<0?0:y>511?511:y;
      index=pixels[y*1024+x];
    }
    const auto p=palette+index*2;
    return uint16_t(p[0])|(uint16_t(p[1])<<8);
  }
  AtlasChannels sampleFixed(uint16_t u,uint16_t v) const {
    if(detailed){u=2*u+8;v=2*v+8;}
    const unsigned x=(u>>4)&(detailed?2047:1023),y=v>>4,tx=u&15,ty=v&15;
    const uint16_t colors[]={cell(x,y),cell(x+1,y),cell(x,y+1),cell(x+1,y+1)};
    const unsigned weight[]={(16-tx)*(16-ty),tx*(16-ty),(16-tx)*ty,tx*ty};
    unsigned red=0,green=0,blue=0;
    for(unsigned i=0;i<4;++i){red+=((colors[i]>>11)&31)*weight[i];green+=((colors[i]>>5)&63)*weight[i];blue+=(colors[i]&31)*weight[i];}
    return {red,green,blue}; // RGB565 channels with eight fractional bits.
  }
  AtlasColor sample(float latitude,float longitude) const {
    const float scale=(detailed?2048.f:1024.f)/360;
    const float u=(longitude+180)*scale-.5f,v=(90-latitude)*scale-.5f;
    const int x=floorf(u),y=floorf(v);const float tx=u-x,ty=v-y;
    const uint16_t colors[]={cell(x,y),cell(x+1,y),cell(x,y+1),cell(x+1,y+1)};
    const float weight[]={(1-tx)*(1-ty),tx*(1-ty),(1-tx)*ty,tx*ty};
    AtlasColor result {};
    for(unsigned i=0;i<4;++i){result.red+=((colors[i]>>11)&31)*weight[i]*(255.f/31);result.green+=((colors[i]>>5)&63)*weight[i]*(255.f/63);result.blue+=(colors[i]&31)*weight[i]*(255.f/31);}
    return result;
  }
};
} }
