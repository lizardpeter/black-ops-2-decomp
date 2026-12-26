// bgame/bg_clientfields.cpp: associate script field sets with their backing snapshot fields.
#ifdef T6_STORE
#include <string.h>
#include "bgame/bg_animation_store.h"
#include "bgame/bg_clientfields_store.h"

extern const NetField matchStateFields[29];
extern const NetField lerpStateFields[1];
extern const NetField playerStateFields[221];
int BG_GetFieldOffset(const NetField *fields, int count, const char *name);
void *Hunk_AllocAlign(int size, int alignment);

static_assert(sizeof(clientFieldCallbacks_s) == 0x2008, "clientFieldCallbacks_s");

// 0040DEA0  BG_InitClientFields, bgame/bg_clientfields.cpp:26 (1400B1410)
void BG_InitClientFields()
{
	bgsClientFields_s *system = bgs->clientFields;
	clientFieldCallbacks_s *pending = system->pendingCallbacks;
	memset(system, 0, sizeof(*system));
	if (pending)
	{
		system->pendingCallbacks = pending;
		memset(pending, 0, sizeof(*pending));
	}

	int offsets[12][8];
	int counts[12];
	counts[0] = 8;
	char worldField[] = "archivedState.worldFields[0]";
	for (int i = 0; i < counts[0]; ++i)
	{
		worldField[sizeof(worldField) - 3] = static_cast<char>('0' + i);
		offsets[0][i] = BG_GetFieldOffset(matchStateFields, 29, worldField);
	}
	for (int i = 1; i < 12; ++i)
	{
		if (i == 4)
		{
			counts[i] = 1;
			offsets[i][0] = BG_GetFieldOffset(playerStateFields, 221, "entityStateClientFields");
		}
		else if (i == 5)
		{
			// B1010: the game looks up all three offsets but only allocates the first two.
			counts[i] = 2;
			offsets[i][0] = BG_GetFieldOffset(playerStateFields, 221, "clientFields");
			offsets[i][1] = BG_GetFieldOffset(playerStateFields, 221, "clientFields2");
			offsets[i][2] = BG_GetFieldOffset(playerStateFields, 221, "clientFields3");
		}
		else
		{
			counts[i] = 1;
			offsets[i][0] = BG_GetFieldOffset(lerpStateFields, 1, "clientFields");
		}
	}

	for (int i = 0; i < 12; ++i)
	{
		clientFieldSet_s &set = system->clientFieldSets[i];
		set.numNetFields = counts[i];
		set.pNetFields = static_cast<clientFieldNetfield_s *>(Hunk_AllocAlign(counts[i] * sizeof(clientFieldNetfield_s), 32));
		for (int j = 0; j < counts[i]; ++j)
		{
			set.pNetFields[j].netFieldOffset = offsets[i][j];
			set.pNetFields[j].bitsUsed = 0;
		}
	}
}
#endif
