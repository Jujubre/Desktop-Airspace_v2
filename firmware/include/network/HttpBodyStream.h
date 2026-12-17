#pragma once
#include <Arduino.h>
#include "HttpBodyReader.h"

namespace micro_radar { namespace network {
class HttpBodyStream : public Stream {
 public:
  HttpBodyStream(Stream& source, bool chunked) : source_(source), reader_(next, &source, chunked) {}
  int read() override { return reader_.read(); }
  size_t readBytes(char* buffer, size_t length) override {
    size_t count = 0;
    while (count < length) {
      const int value = read();
      if (value < 0) break;
      buffer[count++] = static_cast<char>(value);
    }
    return count;
  }
  size_t readBytes(uint8_t* buffer, size_t length) override {
    return readBytes(reinterpret_cast<char*>(buffer), length);
  }
  int available() override { return source_.available(); }
  int peek() override { return -1; }
  void flush() override {}
  size_t write(uint8_t) override { return 0; }
  bool failed() const { return reader_.failed(); }
 private:
  static int next(void* source) {
    char byte;
    return static_cast<Stream*>(source)->readBytes(&byte, 1) == 1 ? static_cast<unsigned char>(byte) : -1;
  }
  Stream& source_;
  HttpBodyReader reader_;
};
} }
