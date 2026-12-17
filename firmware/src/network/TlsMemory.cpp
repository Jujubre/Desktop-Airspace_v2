#include "network/TlsMemory.h"
#include <Arduino.h>
#include <esp_heap_caps.h>
#include <esp_idf_version.h>
#if ESP_IDF_VERSION_MAJOR >= 5
#include <mbedtls/platform.h>
#endif
namespace micro_radar { namespace network {
namespace {
bool externalTls = false;
#if ESP_IDF_VERSION_MAJOR >= 5
void* tlsCalloc(size_t count, size_t size) {
  void* result = heap_caps_calloc(count, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!result) result = heap_caps_calloc(count, size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  return result;
}
#endif
}
void configureTlsMemory() {
#if ESP_IDF_VERSION_MAJOR >= 5
  // Set the supported mbedTLS allocator hook once, before starting network tasks.
  if (psramFound()) externalTls = mbedtls_platform_set_calloc_free(tlsCalloc, heap_caps_free) == 0;
#endif
  Serial.printf("TLS allocations: %s\n", externalTls ? "PSRAM preferred, internal fallback" : "SDK default");
}
bool tlsUsesExternalMemory() { return externalTls; }
bool tlsHeadroom(bool interactive) {
  const TlsMemoryState state {ESP.getFreeHeap(), ESP.getMaxAllocHeap(), ESP.getFreePsram(),
    static_cast<uint32_t>(heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)), externalTls};
  return tlsMemoryAvailable(state, interactive);
}
} }
