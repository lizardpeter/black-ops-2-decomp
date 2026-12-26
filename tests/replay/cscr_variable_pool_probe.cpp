// verify_cscr_variable_pool.py. Stop at the out-of-memory boundary and record the unlock order.
#include "clientscript/cscr_variable.h"
#include "clientscript/cscr_variable_pool_store.h"
#include "universal/win_common.h"

#include <csetjmp>

#define MS __attribute__((ms_abi))

PhysicalMemory g_mem;
int g_overAllocatedSize;

namespace
{
alignas(4096) unsigned char space[0x900000];
std::jmp_buf trap;
unsigned int *out;
void *lock;
}  // namespace

void Sys_EnterCriticalSection(CriticalSection which) { out[0] = which; }
void Sys_LeaveCriticalSection(CriticalSection which) { out[1] = which; }
extern "C" [[noreturn]] void Store_SkinAllocFatal()
{
	out[2] = out[1] == out[0] ? 1 : 2;
	std::longjmp(trap, 1);
}

extern "C" MS void EnterHook(void *p) { out[0] = p == lock ? 22 : ~0u; }
extern "C" MS void LeaveHook(void *p) { out[1] = p == lock ? 22 : ~0u; }
extern "C" MS void FatalHook() { Store_SkinAllocFatal(); }

extern "C" void PoolRun(unsigned char *base, unsigned int *rva, unsigned int low, unsigned int high,
                        unsigned int size, unsigned int alignment, unsigned int *result)
{
	PhysicalMemory &mem = base ? *(PhysicalMemory *)(base + rva[1]) : g_mem;
	int &over = base ? *(int *)(base + rva[2]) : g_overAllocatedSize;
	out = result;
	lock = base ? base + rva[3] : nullptr;
	mem.buf = space;
	mem.prim[0].pos = low;
	mem.prim[1].pos = high;
	over = 0x12345678;
	if (!setjmp(trap))
	{
		using Allocate = void *(MS *)(unsigned int, unsigned int);
		auto *p = base ? ((Allocate)(base + rva[0]))(size, alignment) : Scr_AllocVariablePool(size, alignment);
		out[3] = (unsigned char *)p - space;
	}
	out[4] = mem.prim[0].pos;
	out[5] = mem.prim[1].pos;
	out[6] = over;
}
