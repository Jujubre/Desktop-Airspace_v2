// Arduino 3.2.0 NetworkManager::hostByName clears lwIP's DNS cache from a
// caller task when network address availability changes. Clearing pending
// SNTP lookups invokes callbacks that can allocate UDP PCBs and therefore
// requires the TCP/IP core lock. Keep the SDK untouched; wrap only this call.
#include <lwip/tcpip.h>

extern "C" void __real_dns_clear_cache(void);
extern "C" void __wrap_dns_clear_cache(void) {
#if LWIP_TCPIP_CORE_LOCKING
  const bool alreadyLocked=sys_thread_tcpip(LWIP_CORE_LOCK_QUERY_HOLDER);
  if (!alreadyLocked) LOCK_TCPIP_CORE();
  __real_dns_clear_cache();
  if (!alreadyLocked) UNLOCK_TCPIP_CORE();
#else
  __real_dns_clear_cache();
#endif
}
