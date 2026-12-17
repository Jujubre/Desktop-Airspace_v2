#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
inline uint32_t ticks=0, pauses=0;
inline uint32_t millis(){return ticks;}
inline void vTaskDelay(unsigned n){ticks+=n;++pauses;}
class WiFiClientSecure {
 public:
  std::string bytes;
  size_t position=0;
  uint32_t started=0, arrival=0, timeout=20, readCost=0;
  bool stopped=false;
  virtual ~WiFiClientSecure()=default;
  virtual int available(){return !stopped&&ticks-started>=arrival?bytes.size()-position:0;}
  virtual int read(){uint8_t b;return read(&b,1)==1?b:-1;}
  virtual int read(uint8_t* target,size_t length){
    if(!available())return -1; // The SDK returns this for a temporary TLS gap.
    const size_t count=std::min(length,bytes.size()-position);
    std::memcpy(target,bytes.data()+position,count);position+=count;ticks+=readCost;return count;
  }
  virtual size_t readBytes(char*,size_t){return 0;}
  virtual size_t readBytes(uint8_t*,size_t){return 0;}
  bool connected(){return !stopped;}
  void stop(){stopped=true;}
  uint32_t getTimeout(){return timeout;}
};
