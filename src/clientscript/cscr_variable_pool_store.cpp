// clientscript/cscr_variable.cpp, Store build: the physical-memory allocation used in Scr_InitVariables.
#ifdef T6_STORE
#include "clientscript/cscr_variable.h"
#include "clientscript/cscr_variable_pool_store.h"
#include "t6_static.h"
#include "universal/win_common.h"

#define T6_SOURCE "universal/physicalmemory.cpp"
T6_STATIC PhysicalMemory g_mem T6_AT("", "g_mem");
T6_STATIC int g_overAllocatedSize T6_AT("", "g_overAllocatedSize");
#undef T6_SOURCE

extern "C" [[noreturn]] void Store_SkinAllocFatal();

// Store MP 14050C180, ZM 14050D310. Name made up: a specialization of _PMem_AllocNamed
// (server 0078C040) for PHYS_ALLOC_HIGH. 1441FB718 is slot 22 from the Store's s_criticalSection.
void *Scr_AllocVariablePool(unsigned int size, unsigned int alignment)
{
	constexpr CriticalSection CRITSECT_MEM_ALLOC1 = (CriticalSection)0x16;
	Sys_EnterCriticalSection(CRITSECT_MEM_ALLOC1);
	const unsigned int pos = (g_mem.prim[1].pos - size) & -alignment;
	g_overAllocatedSize = (int)(g_mem.prim[0].pos - pos);
	if (g_overAllocatedSize > 0)
	{
		Sys_LeaveCriticalSection(CRITSECT_MEM_ALLOC1);
		Store_SkinAllocFatal();  // bugs.tsv B0475
	}
	g_mem.prim[1].pos = pos;
	void *pool = g_mem.buf + pos;
	Sys_LeaveCriticalSection(CRITSECT_MEM_ALLOC1);
	return pool;
}
#endif
