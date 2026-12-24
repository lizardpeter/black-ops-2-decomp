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
#endif
