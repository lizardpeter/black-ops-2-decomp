// Compare the lookup sequence against the actual snapshot tables and every allocation and field write.
#include "bgame/bg_animation_store.h"
#include "bgame/bg_clientfields_store.h"
#include <asm/prctl.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <cstring>
#include <strings.h>
#define MS __attribute__((ms_abi))

T6_THREAD bgs_t *bgs;
static bgs_t game;
extern const NetField matchStateFields[29] = {};
extern const NetField lerpStateFields[1] = {};
extern const NetField playerStateFields[221] = {};
static const NetField *tables[3];

struct State
{
	bgsClientFields_s system;
	clientFieldCallbacks_s callbacks;
	alignas(32) clientFieldNetfield_s storage[12][8];
	int allocated;
	int size[12], alignment[12], lookupsAtAllocation[12];
	int lookups;
	int table[21], count[21];
	char name[21][48];
};
static State state, expected;

int BG_GetFieldOffset(const NetField *fields, int count, const char *name)
{
	int table = fields == matchStateFields || fields == tables[0] ? 0 :
	            fields == lerpStateFields || fields == tables[1] ? 1 :
	            fields == playerStateFields || fields == tables[2] ? 2 : -1;
	int index = state.lookups++;
	if (table < 0 || index >= 21 || strlen(name) >= sizeof(state.name[0]))
		__builtin_trap();
	state.table[index] = table;
	state.count[index] = count;
	strcpy(state.name[index], name);
	for (int i = 0; i < count; ++i)
		if (!strcasecmp(tables[table][i].name, name))
			return tables[table][i].offset;
	__builtin_trap();
}

void *Hunk_AllocAlign(int size, int alignment)
{
	int i = state.allocated++;
	if (i >= 12 || size > static_cast<int>(sizeof(state.storage[i])))
		__builtin_trap();
	state.size[i] = size;
	state.alignment[i] = alignment;
	state.lookupsAtAllocation[i] = state.lookups;
	return state.storage[i];
}

extern "C" MS void *Allocate(int size, int alignment) { return Hunk_AllocAlign(size, alignment); }
extern "C" MS int Lookup(const NetField *fields, int count, const char *name)
{
	return BG_GetFieldOffset(fields, count, name);
}
extern "C" MS void *Fill(void *ptr, int value, size_t size) { return memset(ptr, value, size); }

using Init = void (MS *)();
static int Test(Init original)
{
	for (int pending = 0; pending < 2; ++pending)
	{
		for (int side = 0; side < 2; ++side)
		{
			memset(&state, 0, sizeof(state));
			memset(&state.system, 0xAF, sizeof(state.system));
			memset(&state.callbacks, 0xAB, sizeof(state.callbacks));
			memset(&state.storage, 0xBB, sizeof(state.storage));
			state.system.pendingCallbacks = pending ? &state.callbacks : nullptr;
			if (!side)
			{
				original();
				memcpy(&expected, &state, sizeof(state));
			}
			else
			{
				BG_InitClientFields();
				if (state.allocated != 12 || state.lookups != 21 || memcmp(&state, &expected, sizeof(state)))
					return pending + 1;
			}
		}
	}
	return 0;
}

extern "C" int CheckInit(Init original, NetField *match, NetField *lerp, NetField *player)
{
	tables[0] = match;
	tables[1] = lerp;
	tables[2] = player;
	bgs = &game;
	bgs->clientFields = &state.system;
	void *teb[12] = {}, *block[6] = {}, *slots[] = {block};
	teb[11] = slots;
	*reinterpret_cast<unsigned char *>(&block[1]) = 1;
	block[5] = bgs;
	unsigned long previous;
	if (syscall(SYS_arch_prctl, ARCH_GET_GS, &previous) || syscall(SYS_arch_prctl, ARCH_SET_GS, teb))
		return -1;
	int result = Test(original);
	if (syscall(SYS_arch_prctl, ARCH_SET_GS, previous))
		return -2;
	return result;
}
