// universal/mem_userhunk.cpp (CoDMPServer_PC: mem_userhunk.obj)
//
// Hunk users: allocators that each scheme (default, debug, first fit, fixed, null) implements. So far their
// destruction.
#define T6_SOURCE "universal/mem_userhunk.cpp"

#include "universal/mem_userhunk.h"

// 0078AC50  universal/mem_userhunk.cpp:528 (inlined in the Store build)
void Hunk_UserDestroy(HunkUser *user)
{
	g_HunkUserAllocationSchemeMap[user->scheme].Destroy(user);
}
