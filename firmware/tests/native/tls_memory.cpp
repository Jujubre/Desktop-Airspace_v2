#include "network/TlsMemory.h"
#include <cassert>
using namespace micro_radar::network;
int main() {
  // RGB bounce buffers leave a small internal block but plenty of external RAM.
  TlsMemoryState m {56000, 20000, 2500000, 1500000, true};
  assert(tlsMemoryAvailable(m, true) && tlsMemoryAvailable(m, false));
  m.externalTls = false;
  assert(!tlsMemoryAvailable(m, true) && !tlsMemoryAvailable(m, false));
  m = {52000, 30000, 0, 0, false};
  assert(tlsMemoryAvailable(m, true) && !tlsMemoryAvailable(m, false));
  m = {70000, 42000, 0, 0, false}; assert(tlsMemoryAvailable(m, false));
  m = {56000, 20000, 2500000, 1500000, true};
  m.internalFree = 21999; assert(!tlsMemoryAvailable(m, true));
  m.internalFree = 25000; assert(tlsMemoryAvailable(m, true) && !tlsMemoryAvailable(m, false));
  m.internalFree = 56000; m.internalLargest = 7999; assert(!tlsMemoryAvailable(m, true));
  m.internalLargest = 20000; m.externalFree = 255999; assert(!tlsMemoryAvailable(m, true));
  m.externalFree = 2500000; m.externalLargest = 63999; assert(!tlsMemoryAvailable(m, true));
}
