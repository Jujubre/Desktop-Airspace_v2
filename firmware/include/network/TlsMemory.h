#pragma once
#include <stdint.h>
namespace micro_radar { namespace network {
struct TlsMemoryState {
  uint32_t internalFree, internalLargest, externalFree, externalLargest;
  bool externalTls;
};
inline bool tlsMemoryAvailable(const TlsMemoryState& memory, bool interactive) {
  if (!memory.externalTls) {
    return memory.internalFree >= (interactive ? 52000U : 70000U) &&
           memory.internalLargest >= (interactive ? 30000U : 42000U);
  }
  // DMA and socket objects keep an internal reserve; TLS records/certificates
  // live in PSRAM, alongside the frame buffers and other large data.
  return memory.internalFree >= (interactive ? 22000U : 30000U) &&
         memory.internalLargest >= 8000U && memory.externalFree >= 256000U &&
         memory.externalLargest >= 64000U;
}
void configureTlsMemory();
bool tlsUsesExternalMemory();
bool tlsHeadroom(bool interactive);
} }
