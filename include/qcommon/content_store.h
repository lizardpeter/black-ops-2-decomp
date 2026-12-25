// qcommon/content.cpp: the downloadable content packs (Store builds)
#pragma once
#ifdef T6_STORE
#include "qcommon/qcommon.h"

enum { CONTENT_PACK_COUNT = 11 };

// name made up: the content packs, by an item's dlcIndex; the flag a player who has it carries
struct ContentPackInfo
{
	unsigned int flags;
	unsigned char unknown4[0x98 - 4];
};
extern ContentPackInfo store_contentPacks[];
extern bool s_contentPacksOwned[1][CONTENT_PACK_COUNT];  // by controller
int Content_GetEnabledContentPacks();

enum { CONTENT_ANY_PACK = 0x8000 };  // name made up: in every item's mask

// 006C19A0  qcommon/content.cpp:176 (inlined)
static inline bool Content_OwnsAnyByMask(ControllerIndex_t controllerIndex, unsigned int contentMask)
{
	for (int i = 0; i < CONTENT_PACK_COUNT; ++i)
	{
		if ((store_contentPacks[i].flags & contentMask) && s_contentPacksOwned[controllerIndex][i])
			return true;
	}
	return false;
}
#endif
