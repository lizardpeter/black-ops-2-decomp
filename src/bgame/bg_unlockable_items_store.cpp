// bgame/bg_unlockable_items.cpp (Store builds): the unlock tokens and the custom classes' loadouts.
#ifdef T6_STORE

#include "bgame/bg_unlockables_store.h"
#include "live/live_stats_store.h"

// 00410A20  bgame/bg_unlockable_items.cpp:202 (1400B40E0)
int BG_UnlockablesGetCurrentUnlocks(ControllerIndex_t controllerIndex, int unlockIndex)
{
	// LiveStats_MoveToUnlockPath (008D93F0), inlined
	char unlockIndexString[12];
	ddlState_t searchState;
	I_itoa(unlockIndex, unlockIndexString, sizeof(unlockIndexString));
	if (!unlockIndexString[0] || !DDL_MoveTo(&g_statsUnlocksState, &searchState, 1, unlockIndexString))
		return 0;
	unsigned char *buffer = Store_GetStatsBuffer(
	    controllerIndex, "d:\\workspace\\outrun\\t6\\pc\\dev\\code\\src\\bgame\\bg_unlockable_items.cpp",
	    "BG_UnlockablesGetCurrentUnlocks", 0xD3, STATS_LOCATION_NORMAL);
	return DDL_GetUInt(&searchState, buffer);
}

// 00410F40  bgame/bg_unlockable_items.cpp:391 (1400B4520)
// A slot name that isn't one goes on as slot -1.
void BG_UnlockablesEquipClassToSlot(const CACRoot &cacRoot, loadoutClass_t customClass, int itemIndex,
                                    const char *loadoutName)
{
	const int loadoutSlot = BG_UnlockablesGetLoadoutSlotFromString(loadoutName);
	if (BG_UnlockablesGetLoadoutItem(cacRoot, customClass, loadoutSlot) != itemIndex)
	{
		BG_UnlockablesSetLoadoutItem(cacRoot, customClass, loadoutSlot, itemIndex);
		BG_UnlockablesEquipClassSpecialPropertiesToSlot(cacRoot, customClass, itemIndex, loadoutName);
	}
}

// The name of a loadout slot, null for one past the last
static const char *LoadoutName(unsigned int loadoutSlot, unsigned int count)
{
	return loadoutSlot < count ? s_loadoutNames[loadoutSlot] : nullptr;
}

// 00410AF0, 00410BB0, 00410D10, 00410E00  bgame/bg_unlockable_items.cpp:230, 257, 308, 339 (inlined): to a slot of one class, or one that all share
static int MoveToLoadoutSlot(const CACRoot &cacRoot, ddlState_t *searchState, int customClass, int loadoutSlot)
{
	if (!cacRoot.rootState)
		return 0;
	return DDL_MoveTo(cacRoot.rootState, searchState, 3, "customClass", va("%d", customClass),
	                  LoadoutName(loadoutSlot, LOADOUTSLOT_COUNT));
}
static int MoveToGlobalSlot(const CACRoot &cacRoot, ddlState_t *searchState, int loadoutSlot)
{
	if (!cacRoot.rootState)
		return 0;
	return DDL_MoveTo(cacRoot.rootState, searchState, 1, LoadoutName(loadoutSlot, LOADOUTSLOT_COUNT + 1));
}
static bool IsGlobalSlot(int loadoutSlot)
{
	return (unsigned int)(loadoutSlot - LOADOUTSLOT_GLOBAL_FIRST) < LOADOUTSLOT_GLOBAL_COUNT;
}

// 00410CA0  bgame/bg_unlockable_items.cpp:281 (1400B4250)
void BG_UnlockablesSetLoadoutItem(const CACRoot &cacRoot, int customClass, int loadoutSlot, int itemIndex)
{
	if ((unsigned int)(customClass + 1) > CUSTOM_CLASS_COUNT || (unsigned int)(loadoutSlot + 1) > LOADOUTSLOT_COUNT ||
	    !cacRoot.buffer)
		return;
	ddlState_t searchState;
	if (IsGlobalSlot(loadoutSlot) ? MoveToGlobalSlot(cacRoot, &searchState, loadoutSlot)
	                              : MoveToLoadoutSlot(cacRoot, &searchState, customClass, loadoutSlot))
		DDL_SetInt(&searchState, itemIndex, cacRoot.buffer);
}

// 00410EC0  bgame/bg_unlockable_items.cpp:359 (1400B4340)
int BG_UnlockablesGetLoadoutItem(const CACRoot &cacRoot, int customClass, int loadoutSlot)
{
	if (!cacRoot.buffer)
		return -1;
	ddlState_t searchState;
	if (IsGlobalSlot(loadoutSlot))
	{
		if (!MoveToGlobalSlot(cacRoot, &searchState, loadoutSlot))
			return -1;
		return DDL_GetUInt(&searchState, cacRoot.buffer);
	}
	if (customClass >= DEFAULT_CLASS_FIRST && customClass < TOTAL_CLASS_COUNT)
		customClass -= DEFAULT_CLASS_FIRST;
	if ((unsigned int)(loadoutSlot + 1) > LOADOUTSLOT_COUNT ||
	    !MoveToLoadoutSlot(cacRoot, &searchState, customClass, loadoutSlot))
		return -1;
	return DDL_GetUInt(&searchState, cacRoot.buffer);
}
#endif
