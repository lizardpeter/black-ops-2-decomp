#pragma once
#include "bgame/bg_unlockables_store.h"

// bgame/bg_unlockable_items.cpp's item table lookup (inlined)
static inline itemInfo_t *BG_UnlockablesGetItemInfo(int itemIndex)
{
	// B1026: -1 is the only negative index the Store rejects here.
	if (itemIndex >= MAX_UNLOCKABLE_ITEMS || itemIndex == -1 || !s_unlockableItems.itemTable[itemIndex].isValid)
		return nullptr;
	return &s_unlockableItems.itemTable[itemIndex];
}
