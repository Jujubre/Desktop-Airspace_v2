#pragma once
#include <WiFiClientSecure.h>

namespace micro_radar { namespace network {
// HTTPClient's bulk reader uses delay(0), which does not guarantee that IDLE
// runs on this SDK. Slow/empty TLS reads must periodically block for one tick.
class CooperativeTlsClient : public WiFiClientSecure {
 public:
  int available() override { cooperate(); return WiFiClientSecure::available(); }
  int read() override { cooperate(); return WiFiClientSecure::read(); }
  int read(uint8_t* buffer, size_t length) override {
    cooperate(); return WiFiClientSecure::read(buffer, length);
  }
  size_t readBytes(char* buffer, size_t length) override {
    size_t count = 0;
    uint32_t lastData = millis();
    while (count < length) {
      const int received = read(reinterpret_cast<uint8_t*>(buffer) + count, length - count);
      if (received > 0) {
        count += received;
        lastData = millis();
      } else {
        if (!connected()) break;
        if (millis() - lastData >= getTimeout()) { stop(); break; }
        vTaskDelay(1);
      }
    }
    return count;
  }
  size_t readBytes(uint8_t* buffer, size_t length) override {
    return readBytes(reinterpret_cast<char*>(buffer), length);
  }
 private:
  uint32_t lastYieldMs_ = 0;
  void cooperate() {
    const uint32_t now = millis();
    if (now - lastYieldMs_ >= 16) {
      vTaskDelay(1);
      lastYieldMs_ = millis();
    }
  }
};
} }
