#pragma once
#include <cstddef>
#include <cstdint>

namespace micro_radar { namespace network {
// Stream HTTP/1.1 chunk framing without buffering a second aircraft payload.
class HttpBodyReader {
 public:
  HttpBodyReader(int (*next)(void*), void* source, bool chunked)
      : next_(next), source_(source), chunked_(chunked) {}
  int read() {
    if (!chunked_) return next_(source_);
    if (ended_) return -1;
    if (!remaining_) {
      if (separator_ && (next_(source_) != '\r' || next_(source_) != '\n')) return fail();
      uint32_t size = 0;
      unsigned digits = 0, bytes = 0;
      bool extension = false;
      for (;;) {
        const int c = next_(source_);
        if (c < 0 || ++bytes > 96) return fail();
        if (c == '\r') {
          if (!digits || next_(source_) != '\n') return fail();
          break;
        }
        if (c == ';') { if (!digits) return fail(); extension = true; continue; }
        if (extension) continue;
        const int hex = c >= '0' && c <= '9' ? c - '0' :
                        c >= 'a' && c <= 'f' ? c - 'a' + 10 :
                        c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (hex < 0 || ++digits > 8 || size > 0x0fffffffU) return fail();
        size = (size << 4) | static_cast<unsigned>(hex);
      }
      remaining_ = size;
      if (!remaining_) { ended_ = true; return -1; }
      separator_ = true;
    }
    const int value = next_(source_);
    if (value < 0) return fail();
    --remaining_;
    return value;
  }
  bool failed() const { return failed_; }
 private:
  int (*next_)(void*);
  void* source_;
  uint32_t remaining_ = 0;
  bool chunked_, separator_ = false, ended_ = false, failed_ = false;
  int fail() { failed_ = ended_ = true; return -1; }
};
} }
