// bgame/bg_emblems.cpp (Store builds): which emblem icons and backgrounds the player has unlocked and bought. The
// server's dvars that unlock or buy them all (allEmblemsUnlocked, allEmblemsPurchased) are not in the Store's.
#ifdef T6_STORE

#include "bgame/bg_unlockables_store.h"
#include "live/live_stats_store.h"
#include "ui/ui_emblem.h"

// the path in the Store's own build
#define BG_EMBLEMS_CPP "d:\\workspace\\outrun\\t6\\pc\\dev\\code\\src\\bgame\\bg_emblems.cpp"

extern unsigned int s_flushCount;  // goes up when the caches below are out of date
extern PurchasedCount s_backgroundPurchasedCount[];

// bg_emblems.cpp's accessors, inlined: a field of an icon or background, or what an id out of range gives.
static bool IsIconId(short id) { return id >= 0 && id < s_emblemSet->iconCount; }
static bool IsBackgroundId(short id) { return id >= 0 && id < s_emblemSet->backgroundCount; }
static int BG_EmblemsGetIconCost(short id) { return IsIconId(id) ? s_emblemSet->icons[id].cost : -1; }
static int BG_EmblemsGetIconUnlockLevel(short id) { return IsIconId(id) ? s_emblemSet->icons[id].unlockLevel : -1; }
static int BG_EmblemsGetIconUnlockPLevel(short id) { return IsIconId(id) ? s_emblemSet->icons[id].unlockPLevel : -1; }
static int BG_EmblemsGetBackgroundCost(short id) { return IsBackgroundId(id) ? s_emblemSet->backgrounds[id].cost : -1; }
static int BG_EmblemsGetBackgroundUnlockPLevel(short id)
{
	return IsBackgroundId(id) ? s_emblemSet->backgrounds[id].unlockPLevel : -1;
}
// 009309B0  bgame/bg_emblems.cpp:1160
static int BG_EmblemsGetBackgroundUnclassifyAt(short id)
{
	return IsBackgroundId(id) ? s_emblemSet->backgrounds[id].unclassifyAt : 0;
}
static int BG_EmblemsGetBackgroundMTXIndex(short id)  // name made up; not in the server
{
	return IsBackgroundId(id) ? s_emblemSet->backgrounds[id].mtxIndex : -1;
}

// 009300F0  bgame/bg_emblems.cpp:170 (1406112D0)
int BG_EmblemsGetPurchasedLayerCount(ControllerIndex_t controllerIndex)
{
	ddlState_t searchState;
	if (!DDL_MoveTo(&s_playerStatsRootState, &searchState, 2, "emblemStats", "layersPurchased"))
		return 0;
	unsigned char *buffer = Store_GetStatsBuffer(controllerIndex, BG_EMBLEMS_CPP, "BG_EmblemsGetPurchasedLayerCount",
	                                             0xB6, STATS_LOCATION_NORMAL);
	return DDL_GetUInt(&searchState, buffer);
}

// 00931470  bgame/bg_emblems.cpp:560 (140611A30)
// "Classified" while the player has bought fewer icons than it asks for; any player (-1) sees them all.
const char *BG_EmblemsGetIconDesc(ControllerIndex_t controllerIndex, short id)
{
	if (!IsIconId(id))
		return nullptr;
	if (controllerIndex != INVALID_CONTROLLER_PORT)
	{
		const int unclassifyAt = s_emblemSet->icons[id].unclassifyAt;
		if (BG_EmblemsGetResults(controllerIndex, 2, 0)->count < unclassifyAt)
			return "@MENU_CLASSIFIED";
	}
	return s_emblemSet->icons[id].description;
}

// 009304E0  bgame/bg_emblems.cpp:724 (140611F60)
// A challenge can lock an icon; then its prestige does, if it has one, otherwise its level for who never prestiged.
bool BG_EmblemsIsIconLocked(ControllerIndex_t controllerIndex, short id)
{
	const int unlockLevel = BG_EmblemsGetIconUnlockLevel(id);
	const int unlockPLevel = BG_EmblemsGetIconUnlockPLevel(id);
	const int prestige = LiveStats_GetPrestige(controllerIndex);
	if (BG_UnlockablesEmblemLockedByChallenge(controllerIndex, id))
		return true;
	if (unlockPLevel != 0)
		return prestige < unlockPLevel;
	if (prestige > 0)
		return false;
	return LiveStats_GetRank(controllerIndex) < unlockLevel;
}

// 00930580  bgame/bg_emblems.cpp:776 (140612060)
bool BG_EmblemsIsIconPurchased(ControllerIndex_t controllerIndex, short id)
{
	if (BG_EmblemsIsIconLocked(controllerIndex, id))
		return false;
	if (BG_EmblemsGetIconCost(id) == 0)
		return true;
	ddlState_t searchState;
	if (!DDL_MoveTo(&s_playerStatsRootState, &searchState, 4, "emblemStats", "icons", va("%d", id), "purchased"))
		return false;
	unsigned char *buffer = Store_GetStatsBuffer(controllerIndex, BG_EMBLEMS_CPP, "BG_EmblemsIsIconPurchased", 0x31E,
	                                             STATS_LOCATION_NORMAL);
	return DDL_GetUInt(&searchState, buffer) != 0;
}

// 00930660  bgame/bg_emblems.cpp:797 (1406121E0)
// Asking whether a challenge locks each icon and background is what records the ones it no longer does.
void BG_EmblemsCheckEmblemAndBackingUnlocks(ControllerIndex_t controllerIndex)
{
	for (int i = 0; i < s_emblemSet->iconCount; ++i)
		BG_UnlockablesEmblemLockedByChallenge(controllerIndex, i);
	for (int i = 0; i < s_emblemSet->backgroundCount; ++i)
		BG_UnlockablesEmblemBackingLockedByChallenge(controllerIndex, i, false);
}

// 00930E90  bgame/bg_emblems.cpp:1022 (1406127B0)
// Counted again only when s_flushCount has moved.
int BG_EmblemsGetPurchasedBackgroundCount(ControllerIndex_t controllerIndex)
{
	PurchasedCount *purchased = &s_backgroundPurchasedCount[controllerIndex];
	if (purchased->flush == s_flushCount)
		return purchased->count;
	purchased->count = 0;
	const int count = s_emblemSet->backgroundLookupCount;
	for (int i = 0; i < count; ++i)
	{
		const short id = i < s_emblemSet->backgroundLookupCount ? s_emblemSet->backgroundLookup[i] : -1;
		if (BG_EmblemsIsBackgroundPurchased(controllerIndex, id))
			++purchased->count;
	}
	purchased->flush = s_flushCount;
	return purchased->count;
}

// 00931150  bgame/bg_emblems.cpp:1335 (140612DD0)
bool BG_EmblemsIsBackgroundClassified(ControllerIndex_t controllerIndex, short id)
{
	const int unlockPLevel = BG_EmblemsGetBackgroundUnlockPLevel(id);
	if (unlockPLevel != 0 && LiveStats_GetPrestige(controllerIndex) < unlockPLevel)
		return true;
	const int unclassifyAt = BG_EmblemsGetBackgroundUnclassifyAt(id);
	return BG_EmblemsGetPurchasedBackgroundCount(controllerIndex) < unclassifyAt;
}

// 00930A70  bgame/bg_emblems.cpp:1358 (140612EA0)
// One that comes with a micro-transaction is never bought with tokens (the server doesn't test that).
bool BG_EmblemsIsBackgroundPurchased(ControllerIndex_t controllerIndex, short id)
{
	if (BG_EmblemsGetBackgroundMTXIndex(id) != -1)
		return false;
	if (BG_EmblemsGetBackgroundCost(id) == 0)
		return true;
	ddlState_t searchState;
	if (!DDL_MoveTo(&s_playerStatsRootState, &searchState, 4, "emblemStats", "backgrounds", va("%d", id), "purchased"))
		return false;
	unsigned char *buffer = Store_GetStatsBuffer(controllerIndex, BG_EMBLEMS_CPP, "BG_EmblemsIsBackgroundPurchased",
	                                             0x569, STATS_LOCATION_NORMAL);
	return DDL_GetUInt(&searchState, buffer) != 0;
}

// 00930C40  bgame/bg_emblems.cpp:2271 (1406158D0)
void BG_EmblemsClearDefaults()
{
	for (BGDefaultEmblem &def : s_defaultEmblems)
	{
		def.maxlevel = -1;
		def.minlevel = -1;
	}
}

// 00930D90  bgame/bg_emblems.cpp:2306 (1406159E0): layerCount is always 32. Of several emblems for a level the last one
// is on top, with what it leaves empty of the others'.
void BG_EmblemsGenerateDefault(ControllerIndex_t, int level, CompositeEmblemLayer *layers, int)
{
	const int layerCount = MAX_EMBLEM_LAYERS;
	for (int i = 0; i < layerCount; ++i)
		CL_CompositeClearLayer(&layers[i]);
	for (const BGDefaultEmblem &def : s_defaultEmblems)
	{
		if (def.minlevel > level || level > def.maxlevel)
			continue;
		const int count = layerCount <= def.layerCount ? layerCount : def.layerCount;
		memcpy(layers, def.layers, static_cast<ptrdiff_t>(count) * sizeof(CompositeEmblemLayer));
	}
}
#endif
