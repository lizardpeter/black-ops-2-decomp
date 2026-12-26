// bdNet/bdGetHostByName, Store builds.
#ifdef T6_STORE
#include "demonware/bd_platform_socket.h"
#include "demonware/bd_remote_task.h"
#include "demonware/bd_host_lookup.h"
#include <string.h>

using namespace BdThreads;

extern "C" void *BdAllocate(__SIZE_TYPE__);
extern "C" void BdFree(void *);
extern "C" void *BdGetHostByNameVtable[];
extern "C" BdSocketAddress *BdInitPlatformAddress(BdSocketAddress *);
extern "C" void BdStopwatchStart(unsigned long long *);
extern "C" float BdStopwatchElapsed(const unsigned long long *);

namespace
{
constexpr char source[] =
	R"(d:\workspace\outrun\t6\pc\dev\code\DemonWareGDK\bdNet\bdGetHostByName\bdGetHostByName.cpp)";
constexpr char platformSource[] =
	R"(d:\workspace\outrun\t6\pc\dev\code\DemonWareGDK\bdNet\bdGetHostByName\bdGetHostByName-win32.cpp)";
}

extern "C" LookupConfig *BdConstructHostLookupConfig(LookupConfig *config)
{
	config->m_timeout = 10;
	return config;
}

extern "C" void BdHostLookupCheckConfig(const LookupConfig *config)
{
	if (config->m_timeout > 40 || config->m_timeout < 1)
		BdPlatformLog(1, "warn/", "getHostByNameConfig",
		              R"(d:\workspace\outrun\t6\pc\dev\code\DemonWareGDK\bdNet\bdGetHostByName\bdGetHostByNameConfig.cpp)",
		              "bdGetHostByNameConfig::sanityCheckConfig", 36,
		              "Lookup timeout set to %f seconds. This is outside the normal recommended range",
		              config->m_timeout);
}

extern "C" HostLookup *BdConstructHostLookup(HostLookup *self, unsigned stackSize)
{
	BdConstructRunnable(&self->runnable);
	self->runnable.vtable = BdGetHostByNameVtable;
	self->m_timer = 0;
	self->m_status = 0;
	self->m_thread = nullptr;
	BdConstructHostLookupConfig(&self->m_config);
	for (auto &address : self->m_adresses)
		BdInitPlatformAddress(&address);
	self->m_numAddresses = 0;
	self->m_threadStackSize = stackSize;
	return self;
}

extern "C" void BdHostLookupCancel(HostLookup *self)
{
	if (self->m_status == 1)
		self->m_status = 4;  // the platform cancellation hook is empty
	else
		BdPlatformLog(1, "warn/", "gethostbyname", source, "bdGetHostByName::cancelLookup", 118,
		              "No pending lookup to cancel");
}

extern "C" void BdHostLookupQuit(HostLookup *self)
{
	if (!self->m_status)
		return;
	if (self->m_status == 1)
		BdHostLookupCancel(self);
	if (self->m_thread)
	{
		BdThreadJoin(self->m_thread);
		BdDeleteThread(self->m_thread);
		self->m_thread = nullptr;
	}
	else
		BdPlatformLog(2, "err/", "gethostbyname", platformSource, "bdGetHostByName::quit", 57,
		              "Thread pointer already null during quit, this is unexpected.");
	self->m_status = 0;
}

extern "C" void BdDestroyHostLookup(HostLookup *self)
{
	self->runnable.vtable = BdGetHostByNameVtable;
	BdHostLookupQuit(self);
	BdDestroyRunnable(&self->runnable);
}

extern "C" HostLookup *BdDeleteHostLookup(HostLookup *self, unsigned flags)
{
	BdDestroyHostLookup(self);
	if ((flags & 1) && !(flags & 4))
		BdFree(self);
	return self;
}

extern "C" unsigned BdHostLookupGetStatus(const HostLookup *self)
{
	return self->m_status;
}

extern "C" unsigned BdHostLookupGetNumAddresses(const HostLookup *self)
{
	return self->m_numAddresses;
}

extern "C" BdSocketAddress *BdHostLookupGetAddressAt(const HostLookup *self, BdSocketAddress *out, unsigned index)
{
	BdInitPlatformAddress(out);
	if (index < self->m_numAddresses)
		*out = self->m_adresses[index];
	else if (index < 4)
		BdPlatformLog(1, "warn/", "gethostbyname", source, "bdGetHostByName::getAddressAt", 100,
		              "No address at index %u , blank bdInAddr returned", index);
	else
		BdPlatformLog(1, "warn/", "gethostbyname", source, "bdGetHostByName::getAddressAt", 104,
		              "Address at index %u is outside the array , blank bdInAddr returned", index);
	return out;
}

extern "C" void BdHostLookupPump(HostLookup *self)
{
	if (self->m_status != 1)
		BdPlatformLog(0, "info/", "gethostbyname", source, "bdGetHostByName::pump", 77,
		              "Pumping class while no active lookup. This is perfectly safe but not necessary.");
	else
	{
		float timeout = self->m_config.m_timeout;
		if (BdStopwatchElapsed(&self->m_timer) > timeout)
		{
			BdPlatformLog(2, "err/", "gethostbyname", source, "bdGetHostByName::pump", 70,
			              "Lookup has timed out after %f seconds, cancelling thread.", timeout);
			BdHostLookupCancel(self);
			self->m_status = 5;
		}
	}
}

extern "C" bool BdHostLookupStart(HostLookup *self, const char *name, LookupConfig config)
{
	if (self->m_status != 0)
	{
		BdPlatformLog(1, "warn/", "gethostbyname", source, "bdGetHostByName::start", 59,
		              "Cannot start a host name lookup unless class is in the uninitialized state.");
		return false;
	}
	auto *thread = static_cast<Thread *>(BdAllocate(sizeof(Thread)));
	if (thread)
		thread = BdConstructThread(thread, &self->runnable, 0, self->m_threadStackSize);
	self->m_thread = thread;
	self->m_config = config;
	self->m_timer = 0;
	BdStopwatchStart(&self->m_timer);
	BdHostLookupCheckConfig(&config);
	self->m_status = 1;
	bool started = BdThreadStart(self->m_thread, name, strlen(name) + 1);
	if (started)
		BdPlatformLog(0, "info/", "gethostbyname", source, "bdGetHostByName::start", 47, "Lookup started for %s.", name);
	else
	{
		self->m_status = 6;
		BdPlatformLog(2, "err/", "gethostbyname", source, "bdGetHostByName::start", 54,
		              "Failed to start host name lookup thread for %s.", name);
	}
	return started;
}

extern "C" int BdHostLookupRun(HostLookup *self, const char *name)
{
	if (self->m_status == 1)
	{
		self->m_numAddresses = BdGetHostByName(name, self->m_adresses, 4);
		self->m_status = self->m_numAddresses ? 2 : 3;
	}
	else
		BdPlatformLog(1, "warn/", "gethostbyname", platformSource, "bdGetHostByName::run", 34,
		              "Host name lookup thread cannot be started unless a request is pending.");
	return 0;
}
#endif
