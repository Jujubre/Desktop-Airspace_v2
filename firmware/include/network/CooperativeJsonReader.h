#pragma once
#include <algorithm>
#include <cstddef>
#include <cstring>

namespace micro_radar { namespace network {
// ArduinoJson can spend seconds parsing large PSRAM bodies without blocking.
// Bound the work between scheduler breaks, for both byte and block reads.
class CooperativeJsonReader {
 public:
  CooperativeJsonReader(const char* bytes, size_t length, void (*pause)())
      : bytes_(bytes), length_(length), pause_(pause) {}
  int read() {
    if (position_ == length_) return -1;
    const unsigned char value = bytes_[position_++];
    account(1);
    return value;
  }
  size_t readBytes(char* buffer, size_t length) {
    const size_t count = std::min(length, length_ - position_);
    size_t copied = 0;
    while (copied < count) {
      const size_t step = std::min(count - copied, kInterval - sincePause_);
      std::memcpy(buffer + copied, bytes_ + position_, step);
      position_ += step;
      copied += step;
      account(step);
    }
    return count;
  }
 private:
  static constexpr size_t kInterval = 1024;
  const char* bytes_;
  size_t length_, position_ = 0, sincePause_ = 0;
  void (*pause_)();
  void account(size_t count) {
    sincePause_ += count;
    if (sincePause_ == kInterval) {
      sincePause_ = 0;
      if (pause_) pause_();
    }
  }
};
} }
