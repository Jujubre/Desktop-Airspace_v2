#pragma once
#define LWIP_TCPIP_CORE_LOCKING 1
enum { LWIP_CORE_LOCK_QUERY_HOLDER };
bool sys_thread_tcpip(int);
void test_lock();
void test_unlock();
#define LOCK_TCPIP_CORE() test_lock()
#define UNLOCK_TCPIP_CORE() test_unlock()
