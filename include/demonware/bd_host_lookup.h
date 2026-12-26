#pragma once
#include "demonware/bd_platform_socket.h"
#include "demonware/bd_thread_store.h"

namespace BdThreads
{
struct LookupConfig
{
	float m_timeout;
};

struct HostLookup
{
	Runnable runnable;
	unsigned long long m_timer;
	unsigned m_status;
	Thread *m_thread;
	LookupConfig m_config;
	BdSocketAddress m_adresses[4];
	unsigned m_numAddresses;
	int m_handle;
	unsigned m_threadStackSize;
};

static_assert(__builtin_offsetof(HostLookup, m_status) == 0x18);
static_assert(__builtin_offsetof(HostLookup, m_adresses) == 0x2c);
static_assert(__builtin_offsetof(HostLookup, m_numAddresses) == 0x23c);
static_assert(sizeof(HostLookup) == 0x248);
}
