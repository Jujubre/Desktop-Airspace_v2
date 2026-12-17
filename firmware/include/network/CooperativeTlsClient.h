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
