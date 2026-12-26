// bdLobby/bdTwitch/bdTwitch.cpp
#ifdef T6_STORE
#include "demonware/bd_remote_task.h"

extern "C" void *BdAllocate(__SIZE_TYPE__);
extern "C" BdReferencable *BdConstructTaskByteBuffer(void *, unsigned, bool);
extern "C" void BdInitializeTaskBuffer(BdReferencable **, unsigned char, unsigned char);
extern "C" int BdStartRemoteTask(void *, void **, BdReferencable **);
extern "C" void BdSetRemoteTaskResult(void *, void *, unsigned);

namespace
{
void **Start(void **service, void **out, unsigned char method, void *result)
{
	auto *storage = BdAllocate(0x50);
	auto *buffer = storage ? BdConstructTaskByteBuffer(storage, 64, true) : nullptr;
	if (buffer)
		++buffer->count;
	*out = nullptr;
	BdInitializeTaskBuffer(&buffer, 31, method);
	const int error = BdStartRemoteTask(*service, out, &buffer);
	if (error)
		BdPlatformLog(1, "warn/", "twitch",
		              R"(d:\workspace\outrun\t6\pc\dev\code\DemonWareGDK\bdLobby\bdTwitch\bdTwitch.cpp)",
		              method == 4 ? "bdTwitch::getUserInfo" : "bdTwitch::unlinkAccount",
		              method == 4 ? 107 : 69, "Failed to start task: Error %i", error);
	else if (method == 4)
		BdSetRemoteTaskResult(*out, result, 1);
	ReleaseOwned(buffer);
	return out;
}
}

extern "C" void **BdTwitchGetUserInfo(void **service, void **out, void *result)
{
	return Start(service, out, 4, result);
}

extern "C" void **BdTwitchUnlinkAccount(void **service, void **out)
{
	return Start(service, out, 2, nullptr);
}
#endif
