#pragma once
#include "WiFi.h"
#include <cassert>

extern bool dnsActive;
struct AsyncUDPPacket {
  uint8_t* data() { return nullptr; }
  size_t length() { return 0; }
  void write(const uint8_t*, size_t) {}
};
struct AsyncUDP {
  template<class Handler> void onPacket(Handler) {}
  bool listen(IPAddress ip, int port) {
    assert(port == 53 && ip[3] == 1);
    dnsActive = true;
    return true;
  }
  void close() { dnsActive = false; }
};
