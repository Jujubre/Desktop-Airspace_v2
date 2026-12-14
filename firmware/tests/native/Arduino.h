#pragma once
#include <stdint.h>
#include <algorithm>
using std::min;
using std::max;
#include <string>

class String : public std::string {
 public:
  using std::string::string;
  String(const std::string& value) : std::string(value) {}
  bool isEmpty() const { return empty(); }
};

extern uint32_t fakeNow;
inline uint32_t millis() { return fakeNow; }
inline void delay(uint32_t ms) { fakeNow += ms; }
struct FakeSerial {
  template <typename... Args> void printf(const char*, Args...) {}
  void println(const String&) {}
};
extern FakeSerial Serial;
