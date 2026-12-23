#include <cassert>
bool held=false;
unsigned locks=0,unlocks=0,clears=0;
bool sys_thread_tcpip(int) { return held; }
void test_lock() { assert(!held); held=true; ++locks; }
void test_unlock() { assert(held); held=false; ++unlocks; }
extern "C" void __wrap_dns_clear_cache(void);
extern "C" void __real_dns_clear_cache(void) {
  // Simulate the pending SNTP callback's UDP allocation requirement.
  assert(held); ++clears;
}
int main() {
  __wrap_dns_clear_cache();
  assert(!held && locks==1 && unlocks==1 && clears==1);
  held=true;
  __wrap_dns_clear_cache();
  assert(held && locks==1 && unlocks==1 && clears==2);
}
