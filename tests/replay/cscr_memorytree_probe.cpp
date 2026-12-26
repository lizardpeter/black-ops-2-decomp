// verify_cscr_memorytree.py. Keep both trees alive across calls and compare the entire arena,
// including each node's padding, after every mutation. Only the lock and allocation error are hooked.
#include "clientscript/cscr_memorytree_store.h"
#include "universal/win_common.h"

#include <cstring>

#define MS __attribute__((ms_abi))

scrMemTreeGlob_t gScrMemTreeGlob;

namespace
{
struct State
{
	unsigned short heads[17];
	MemoryNode nodes[65536];
};
struct Call
{
	unsigned int result, entered, left, error, unlocked;
};
State states[2];
Call *out;
void *critical;
}  // namespace

void Sys_EnterCriticalSection(CriticalSection lock) { out->entered = lock; }
void Sys_LeaveCriticalSection(CriticalSection lock) { out->left = lock; }
void MT_AllocationError(const char *function, int bytes)
{
	out->error = !std::strcmp(function, "MT_AllocIndex") ? 1 :
	             !std::strcmp(function, "MT_GetSize: max allocation exceeded") ? 2 : 3;
	out->result = bytes;
	out->unlocked = out->left;
}

extern "C" MS void EnterHook(void *p) { out->entered = p == critical ? 31 : ~0u; }
extern "C" MS void LeaveHook(void *p) { out->left = p == critical ? 31 : ~0u; }
extern "C" MS void ErrorHook(const char *function, int bytes) { MT_AllocationError(function, bytes); }

extern "C" void TreeInit(unsigned char *base, unsigned int *rva, bool full)
{
	critical = base + rva[8];
	for (int side = 0; side < 2; ++side)
	{
		auto &glob = side ? gScrMemTreeGlob : *(scrMemTreeGlob_t *)(base + rva[7]);
		auto &state = states[side];
		std::memset(&state, 0, sizeof(state));
		glob.nodes = state.nodes;
		glob.head = state.heads;
		for (int i = 0; i < 256; ++i)
		{
			glob.leftBits[i] = i ? __builtin_ctz(i) : 8;
			glob.numBits[i] = __builtin_popcount(i);
			glob.logBits[i] = i ? 32 - __builtin_clz(i) : 0;
		}
		for (unsigned int i = 0; i < 65536; ++i)
			for (unsigned int j = 0; j < 5; ++j)
				glob.nodes[i].padding[j] = (i << 8) | j;
		if (full)
			for (unsigned int i = 0; i < 16; ++i)
				glob.head[i] = 1u << i;
	}
}

extern "C" int TreeStep(void *fn, int op, int index, int size, Call *results)
{
	for (int side = 0; side < 2; ++side)
	{
		out = &results[side];
		switch (op)
		{
		case 0:
			if (side)
				MT_AddMemoryNode(index, size);
			else
				((void(MS *)(int, int))fn)(index, size);
			break;
		case 1:
			out->result = side ? MT_RemoveMemoryNode(index, size) : ((bool(MS *)(int, int))fn)(index, size);
			break;
		case 2:
			out->result = states[side].heads[size];
			if (side)
				MT_RemoveHeadMemoryNode(size);
			else
				((void(MS *)(int))fn)(size);
			break;
		case 3:
			out->result = side ? MT_GetSize(size) : ((int(MS *)(int))fn)(size);
			break;
		case 4:
			out->result = side ? MT_AllocIndex(size) : ((unsigned int(MS *)(int))fn)(size);
			break;
		case 5:
			if (side)
				MT_FreeIndex(index, size);
			else
				((void(MS *)(unsigned int, int))fn)(index, size);
			break;
		case 6:
			if (side)
				MT_Free(&states[1].nodes[index], size);
			else
				((void(MS *)(void *, int))fn)(&states[0].nodes[index], size);
			break;
		}
	}
	return std::memcmp(&states[0], &states[1], sizeof(State));
}
