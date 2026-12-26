// universal/physicalmemory.cpp, enhanced (P0154; Store ZM): 1 GB for the maps' data instead of 512 MB.
//
// WinMain (Store ZM 14049CEF3) sets aside one block of 512 MB for all fastfiles, the scripts' variables and what the
// game allocates at start-up, and ends the game with an out of memory error when it is used up (B0210). The largest
// official map takes about 360 MB of it. The unreleased maps were converted from builds with everything in one zone,
// and Shi No Numa, Shangri-La and Moon don't fit.
//
// WinMain has the allocation inline, so the block is exchanged for a larger one right after, before anything is in it.
// Positions in it are ints, which 1 GB is within.
#if defined(T6_STORE) && defined(T6_STORE_ZM)
#include <windows.h>

struct PhysicalMemoryAllocation
{
	const char *name;
	unsigned int pos;
};
struct PhysicalMemoryPrim
{
	const char *allocName;
	unsigned int allocListCount;
	unsigned int pos;
	PhysicalMemoryAllocation allocList[80];
};
struct PhysicalMemory  // Store ZM 1441B0580
{
	const char *name;
	char *buf;
	PhysicalMemoryPrim prim[2];  // from the start up, and from the end down
	unsigned long long size;
};
static_assert(sizeof(PhysicalMemoryPrim) == 0x510 && sizeof(PhysicalMemory) == 0xA38, "PhysicalMemory");
extern "C" PhysicalMemory g_mem;

// P0009: best-effort sample of the two fronts of the zone pool. No allocator lock,
// allocation-list walk or dereference of a pointer owned by the loading thread.
bool PMem_SampleUsage(unsigned &low, unsigned &high)
{
	const unsigned long long size = g_mem.size;
	if (!g_mem.buf || (size != 0x20000000 && size != 0x40000000))
		return false;
	const unsigned first = __atomic_load_n(&g_mem.prim[0].pos, __ATOMIC_RELAXED);
	const unsigned second = __atomic_load_n(&g_mem.prim[1].pos, __ATOMIC_RELAXED);
	if (first > second || second > size)
		return false;
	low = first;
	high = (unsigned)size - second;
	return true;
}

void PMem_Enlarge()
{
	constexpr unsigned int originalSize = 0x20000000, size = 0x40000000;
	if (!g_mem.buf || g_mem.size != originalSize || g_mem.prim[0].allocListCount || g_mem.prim[0].pos ||
	    g_mem.prim[1].allocListCount || g_mem.prim[1].pos != originalSize)
		return;
	char *memory = static_cast<char *>(VirtualAlloc(nullptr, size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
	if (!memory)
		return;  // not enough memory: the original's block, which every official map fits
	VirtualFree(g_mem.buf, 0, MEM_RELEASE);
	g_mem.buf = memory;
	g_mem.size = size;
	g_mem.prim[1].pos = size;
}
#endif
