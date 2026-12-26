// bgame/bg_unlockable_items_mp.cpp (Store builds): what the player's rank, prestige, challenges, weapon levels and
// tokens unlock, and the console commands of the class menus.
#ifdef T6_STORE

#include <stdlib.h>

#include "bgame/bg_unlockables_store.h"
#include "live/live_storage_store.h"
#include "live/live_user_store.h"
#include "qcommon/com_gamemodes_store.h"
#include "qcommon/content_store.h"
#include "universal/com_hash_store.h"
#include "universal/com_stringtable_store.h"

// the path in the Store's own build
#define BG_UNLOCKABLE_ITEMS_MP_CPP \
	"d:\\workspace\\outrun\\t6\\pc\\dev\\code\\src\\bgame\\bg_unlockable_items_mp.cpp"

int Cmd_Argc();
const char *Cmd_Argv(int argIndex);

// client_mp/cl_milestone.cpp: the stat a challenge counts for one weapon, group, attachment or game type
const char *CL_GetChallengeStatName(challengeTableRow_t *challengeRow, int index);

// live/live_elite.cpp
enum EliteStats_e
{
	ELITE_STATS_MEMBER = 0,
};
bool Com_IsDedicatedServer();
bool LiveElite_IsAvailable();
bool LiveElite_GetStatValue(ControllerIndex_t controllerIndex, EliteStats_e stat);

// bgame/bg_weapons_attachment.cpp: the weapon options (camouflage, reticle, tag ..) of the attachment table
struct WeaponAttachmentTableEntry
{
	const char *displayName;
	const char *referenceName;
	const char *pointName;
	const char *imageName;
	const char *description;
	signed char allocationCost;
	signed char count;
	signed char unlockLvl;
	signed char unlockPLevel : 7;
	unsigned char isElite : 1;
	int referenceHash;
};
static_assert(sizeof(WeaponAttachmentTableEntry) == 0x30, "WeaponAttachmentTableEntry");

struct WeaponOptionTableEntry
{
	short weaponOptionIndex;
	short subOtionIndex;
	int weaponOptionGroup;  // eWeaponOptionGroup
	WeaponAttachmentTableEntry values;
	bool isValid;
};
static_assert(sizeof(WeaponOptionTableEntry) == 0x40, "WeaponOptionTableEntry");
static_assert(__builtin_offsetof(WeaponOptionTableEntry, isValid) == 0x38, "WeaponOptionTableEntry.isValid");

extern int s_numweaponTableWeaponOptionsForGroup[6];
extern WeaponOptionTableEntry s_weaponTableWeaponOptions[];
int BG_GetWeaponOptionUnlockPLevel(int weaponOption);

extern const dvar_t *tu7_itemOptionLockedCheck;   // "tu7_itemOptionLocked"
extern const dvar_t *tu7_itemOptionLockedResult;
extern const char *s_prestigeTokenNames[PRESTIGE_TOKEN_COUNT];

// 00954DA0  bgame/bg_unlockable_items_mp.cpp:348 (140635440)
int BG_UnlockablesCompareItemsBySortKey(const void *a, const void *b)
{
	const itemInfo_t *left = *static_cast<itemInfo_t *const *>(a);
	const itemInfo_t *right = *static_cast<itemInfo_t *const *>(b);
	int order = left->sortKey - right->sortKey;
	return order ? order : left->index - right->index;
}

// 00954E30  bgame/bg_unlockable_items_mp.cpp:382 (140635460)
bool BG_UnlockablesIsGrenadeOrEquipment(itemInfo_t *item)
{
	return item->loadoutSlot == LOADOUTSLOT_PRIMARY_GRENADE || item->loadoutSlot == LOADOUTSLOT_SPECIAL_GRENADE;
}

// 00954E50  bgame/bg_unlockable_items_mp.cpp:394 (140635480)
bool BG_UnlockablesIsPrimaryOrSecondary(itemInfo_t *item)
{
	return item->loadoutSlot == LOADOUTSLOT_PRIMARY_WEAPON || item->loadoutSlot == LOADOUTSLOT_SECONDARY_WEAPON;
}

// 009556B0  bgame/bg_unlockable_items_mp.cpp:1020 (140636290)
int BG_UnlockablesCompareGunLevelRows(const void *a, const void *b)
{
	const gunLevelRow_t *left = static_cast<const gunLevelRow_t *>(a);
	const gunLevelRow_t *right = static_cast<const gunLevelRow_t *>(b);
	int order = left->itemIndex - right->itemIndex;
	return order ? order : left->rankID - right->rankID;
}

// 009552D0  bgame/bg_unlockable_items_mp.cpp:757 (inlined). An index below -1 isn't caught.
static itemInfo_t *BG_UnlockablesGetItemInfo(int itemIndex)
{
	if (itemIndex >= MAX_UNLOCKABLE_ITEMS || itemIndex == -1 || !s_unlockableItems.itemTable[itemIndex].isValid)
		return nullptr;
	return &s_unlockableItems.itemTable[itemIndex];
}

// 00955800  bgame/bg_unlockable_items_mp.cpp:1421 (inlined). In public matches the server also has a dvar for it.
static bool BG_UnlockablesAllItemsUnlocked()
{
	if (Com_GameMode_IsMode(GAMEMODE_LEAGUE_MATCH))
		return true;
	const bool online = Com_SessionMode_IsMode(SESSIONMODE_ONLINE);
	const bool isPrivate = Com_SessionMode_IsMode(SESSIONMODE_PRIVATE);
	if (online && !isPrivate)
		return false;
	if (Com_GameMode_IsMode(GAMEMODE_LOCAL_SPLITSCREEN) || Com_SessionMode_IsMode(SESSIONMODE_SYSTEMLINK))
		return true;
	return online && isPrivate && !Com_GameMode_IsMode(GAMEMODE_THEATER);
}

// 0050A970  client_mp/cl_milestone.cpp:605 (inlined)
static challengeTableRow_t *CL_GetChallengeRowByIndex(unsigned short index)
{
	if (index >= MAX_CHALLENGES || s_challengeTableInfo.challengeRowIndices[index] == -1)
		return nullptr;
	return &s_challengeTableInfo.challengeTable[s_challengeTableInfo.challengeRowIndices[index]];
}

// 009723E0  bgame/bg_weapons_attachment.cpp:493 (inlined)
static bool BG_GetWeaponOptionIsElite(int weaponOption)
{
	int count = 0;
	for (int i = 0; i < 6; ++i)
		count += s_numweaponTableWeaponOptionsForGroup[i];
	return weaponOption >= 0 && weaponOption < count && s_weaponTableWeaponOptions[weaponOption].isValid &&
	       s_weaponTableWeaponOptions[weaponOption].values.isElite;
}

// 00930BF0, 00930C20  bgame/bg_emblems.cpp:1732, 1744 (inlined). An index below 0 isn't caught.
static emblemChallengeLookup_t *BG_EmblemGetChallengeLookup(short emblemIndex)
{
	if (emblemIndex < s_emblemSet->iconCount &&
	    s_emblemChallengeTable.emblemChallengeLookups[emblemIndex].challengeIndex != -1)
		return &s_emblemChallengeTable.emblemChallengeLookups[emblemIndex];
	return nullptr;
}

static emblemChallengeLookup_t *BG_EmblemBackingGetChallengeLookup(short backingIndex)
{
	if (backingIndex < s_emblemSet->backgroundCount)
		return &s_emblemChallengeTable.backingChallengeLookups[backingIndex];
	return nullptr;
}

// 00958EE0  bgame/bg_unlockable_items_mp.cpp:1121 (140636550)
// An item without weapon levels is always at its highest; one with them has to have prestiged too.
bool BG_UnlockablesIsMaxLevelFromBuffer(unsigned char *statsBuffer, int itemIndex)
{
	const itemInfo_t *itemInfo = BG_UnlockablesGetItemInfo(itemIndex);
	if (!itemInfo || !itemInfo->firstGunLevelRow)
		return true;
	if (BG_UnlockablesGetGunPLevelFromBuffer(statsBuffer, itemIndex) < 2)
		return false;
	const int xp = BG_UnlockablesGetGunXPFromBuffer(statsBuffer, itemIndex);
	for (const gunLevelRow_t *row = itemInfo->firstGunLevelRow; row->itemIndex == itemIndex; ++row)
	{
		if (xp < row->targetXP)
			return false;
	}
	return true;
}

// 009560E0  bgame/bg_unlockable_items_mp.cpp:2140 (140637B50)
// Marks the token of the player's current prestige spent, and what on. True if that last part was written.
bool BG_UnlockablesSpendPrestigeToken(unsigned char *buffer, prestigeTokenType_e tokenType)
{
	const int pLevel = LiveStats_GetPlayerStatByKeyFromBuffer(MP_PLAYERSTATSKEY_PLEVEL, buffer);
	if (BG_UnlockablesIsPrestigeTokenSpent(buffer, pLevel) || pLevel <= 0)
		return false;
	ddlState_t searchState;
	if (!DDL_MoveTo(&s_playerStatsRootState, &searchState, 3, "prestigeTokens", va("%d", pLevel), "tokenSpent"))
		return false;
	DDL_SetUInt(&searchState, 1, buffer);
	if (!DDL_MoveTo(&s_playerStatsRootState, &searchState, 4, "prestigeTokens", va("%d", pLevel), "tokenType",
	                s_prestigeTokenNames[tokenType]))
		return false;
	return DDL_SetUInt(&searchState, 1, buffer) != 0;
}

// 00956390  bgame/bg_unlockable_items_mp.cpp:2242 (140637E40)
bool BG_UnlockablesIsItemLockedFromBuffer(unsigned char *buffer, int itemIndex)
{
	if (BG_UnlockablesAllItemsUnlocked() || BG_UnlockablesIsItemPermanentlyUnlockedFromBuffer(buffer, itemIndex))
		return false;
	const int pLevel = LiveStats_GetPlayerStatByKeyFromBuffer(MP_PLAYERSTATSKEY_PLEVEL, buffer);
	const int rank = CL_GetRankForXp(LiveStats_GetPlayerStatByKeyFromBuffer(MP_PLAYERSTATSKEY_RANKXP, buffer));
	const itemInfo_t *itemInfo = BG_UnlockablesGetItemInfo(itemIndex);
	if (!itemInfo)
		return true;
	if (itemInfo->unlockPLevel < 0 && pLevel != 0)
		return false;
	return itemInfo->unlockLevel > rank || itemInfo->unlockPLevel > pLevel;
}

// 00959020  bgame/bg_unlockable_items_mp.cpp:2272 (140637F50)
// Not locked: any controller but the first, and while the stats aren't there.
bool BG_UnlockablesIsItemLocked(ControllerIndex_t controllerIndex, int itemIndex)
{
	if (controllerIndex != CONTROLLER_INDEX_0)
		return false;
	if (!BG_UnlockablesIsItemDLCAvailable(controllerIndex, itemIndex))
		return true;
	if (!LiveStorage_StatsReadyToWrite(controllerIndex))
		return false;
	unsigned char *buffer = Store_GetStatsBuffer(controllerIndex, BG_UNLOCKABLE_ITEMS_MP_CPP, "BG_UnlockablesIsItemLocked",
	                                             0x8EE, STATS_LOCATION_NORMAL);
	return buffer && BG_UnlockablesIsItemLockedFromBuffer(buffer, itemIndex);
}

// 009590F0  bgame/bg_unlockable_items_mp.cpp:2390 (140638150)
// Unlocked and not looked at yet. An item that can't be put in a class (allocationCost below 0) is never new.
bool BG_UnlockablesIsItemNew(ControllerIndex_t controllerIndex, int itemIndex)
{
	if (!LiveStorage_StatsReadyToWrite(controllerIndex) || BG_UnlockablesAllItemsUnlocked() ||
	    BG_UnlockablesIsItemLocked(controllerIndex, itemIndex))
		return false;
	const itemInfo_t *itemInfo = BG_UnlockablesGetItemInfo(itemIndex);
	if (!itemInfo || itemInfo->allocationCost < 0)
		return false;
	ddlState_t searchState;
	if (!DDL_MoveTo(&s_playerStatsRootState, &searchState, 3, "itemStats", va("%d", itemIndex), "markedOld"))
		return false;
	unsigned char *buffer = Store_GetStatsBuffer(controllerIndex, BG_UNLOCKABLE_ITEMS_MP_CPP, "BG_UnlockablesIsItemNew",
	                                             0x9AB, STATS_LOCATION_NORMAL);
	return DDL_GetUInt(&searchState, buffer) == 0;
}

// 00956550  bgame/bg_unlockable_items_mp.cpp:2686 (140638A60)
bool BG_UnlockablesSetItemPurchased(ControllerIndex_t controllerIndex, int itemIndex, bool isPurchased)
{
	ddlState_t searchState;
	if (!DDL_MoveTo(&s_playerStatsRootState, &searchState, 3, "itemStats", va("%d", itemIndex), "purchased"))
		return false;
	unsigned char *buffer = Store_GetStatsBuffer(controllerIndex, BG_UNLOCKABLE_ITEMS_MP_CPP,
	                                             "BG_UnlockablesSetItemPurchased", 0xAD3, STATS_LOCATION_NORMAL);
	// the server calls DDL_SetUInt; the Store has one copy of both
	return DDL_SetInt(&searchState, isPurchased, buffer) != 0;
}

// 009568A0  bgame/bg_unlockable_items_mp.cpp:3084 (140639860)
int BG_UnlockablesGetGunXPFromBuffer(unsigned char *statsBuffer, int itemIndex)
{
	if (!statsBuffer)
		return 0;
	ddlState_t searchState;
	if (!DDL_MoveTo(&s_playerStatsRootState, &searchState, 3, "ItemStats", va("%d", itemIndex), "xp"))
		return 0;
	return DDL_GetUInt(&searchState, statsBuffer);
}

// 00956950  bgame/bg_unlockable_items_mp.cpp:3107 (140639910)
int BG_UnlockablesGetGunPLevelFromBuffer(unsigned char *statsBuffer, int itemIndex)
{
	if (!statsBuffer)
		return 0;
	ddlState_t searchState;
	if (!DDL_MoveTo(&s_playerStatsRootState, &searchState, 3, "ItemStats", va("%d", itemIndex), "pLevel"))
		return 0;
	return DDL_GetUInt(&searchState, statsBuffer);
}

// 00956BF0  bgame/bg_unlockable_items_mp.cpp:3334 (140639B00)
// Gets the player's prestige and rank for nothing, as the server's (which hands them on to a function that ignores
// them); of the rank the Store kept only the reading of the XP. Not locked while the stats aren't there.
bool BG_UnlockablesIsItemAttachmentLocked(ControllerIndex_t controllerIndex, int itemIndex, int attachmentNum)
{
	LiveStats_GetPrestige(controllerIndex);
	if (LiveStorage_StatsReadyToWrite(controllerIndex))
		LiveStats_GetXp(controllerIndex);
	if (!LiveStorage_StatsReadyToWrite(controllerIndex))
		return false;
	unsigned char *statsBuffer = Store_GetStatsBuffer(controllerIndex, BG_UNLOCKABLE_ITEMS_MP_CPP,
	                                                  "BG_UnlockablesIsItemAttachmentLocked", 0xD56,
	                                                  STATS_LOCATION_NORMAL);
	return statsBuffer && BG_UnlockablesIsItemAttachmentLockedFromBuffer(statsBuffer, itemIndex, attachmentNum);
}

// 00956DE0  bgame/bg_unlockable_items_mp.cpp:3635 (14063A040)
// Where the stat a challenge counts is: the player's own, or a weapon's, game type's, group's or attachment's.
int BG_UnlockablesGetStatPathForChallenge(ddlState_t *resultState, challengeTableRow_t *challengeRow, int index)
{
	if (!challengeRow)
		return 0;
	const char *statType = challengeRow->isLifeTime ? "statValue" : "challengeValue";
	const char *statName =
	    challengeRow->isMastery ? challengeRow->challengeStatName : CL_GetChallengeStatName(challengeRow, index);
	if (!statName)
		return 0;
	switch (challengeRow->type)
	{
	case 0:
		return DDL_MoveTo(&g_statsPlayerState, resultState, 2, statName, statType);
	case 1:
		return LiveStats_MoveToWeaponStatPath(resultState, index, statName, statType);
	case 2:
		return LiveStats_MoveToGameTypeStatPath(resultState, statName, statType, index);
	case 3:
		return LiveStats_MoveToGroupStatPath(resultState, index, statName, statType);
	case 4:
		return LiveStats_MoveToAttachmentStatPath(resultState, index, statName, statType);
	}
	return 0;
}

// 00957020  bgame/bg_unlockable_items_mp.cpp:3729 (14063A3E0)
// An Elite option is also locked for who isn't a member, or where there is no Elite service. Without a stats buffer
// everything is locked.
bool BG_UnlockablesItemOptionLocked(ControllerIndex_t controllerIndex, int itemIndex, int optionIndex)
{
	if (BG_UnlockablesItemOptionLockedByChallenge(controllerIndex, itemIndex, optionIndex))
		return true;
	if (BG_GetWeaponOptionIsElite(optionIndex) &&
	    (Com_IsDedicatedServer() || !LiveElite_IsAvailable() ||
	     !LiveElite_GetStatValue(controllerIndex, ELITE_STATS_MEMBER)))
		return true;
	if (Store_DvarGetBool(tu7_itemOptionLockedCheck) && !LiveStorage_StatsReadyToWrite(controllerIndex))
		return Store_DvarGetBool(tu7_itemOptionLockedResult);
	unsigned char *statsBuffer = Store_GetStatsBuffer(controllerIndex, BG_UNLOCKABLE_ITEMS_MP_CPP,
	                                                  "BG_UnlockablesItemOptionLocked", 0xEEE, STATS_LOCATION_NORMAL);
	if (!statsBuffer)
		return true;
	const int pLevel = BG_UnlockablesGetGunPLevelFromBuffer(statsBuffer, itemIndex);
	return pLevel < BG_GetWeaponOptionUnlockPLevel(optionIndex);
}

// 009597F0  bgame/bg_unlockable_items_mp.cpp:3819 (14063A5A0)
bool BG_UnlockablesEmblemOrBackingLockedByChallenge(ControllerIndex_t controllerIndex,
                                                    emblemChallengeLookup_t *challengeLookup, bool otherPlayer)
{
	unsigned char *statsBuffer =
	    Store_GetStatsBuffer(controllerIndex, BG_UNLOCKABLE_ITEMS_MP_CPP, "BG_UnlockablesEmblemOrBackingLockedByChallenge",
	                         0xF38, otherPlayer ? STATS_LOCATION_OTHERPLAYER : STATS_LOCATION_NORMAL);
	if (!statsBuffer || !challengeLookup)
		return false;
	challengeTableRow_t *challengeRow = CL_GetChallengeRowByIndex(challengeLookup->challengeIndex);
	if (!challengeRow)
		return false;
	const int itemIndex = challengeLookup->itemIndex;
	if (challengeRow->isMastery || challengeRow->isMaxLevel)
	{
		if (!BG_UnlockablesIsMaxLevelFromBuffer(statsBuffer, itemIndex))
			return true;
		if (challengeRow->isMaxLevel)
			return false;
	}
	else if (challengeRow->isItemUnlocked)
	{
		if (!BG_UnlockablesIsItemDLCAvailable(controllerIndex, itemIndex))
			return true;
		return !BG_UnlockablesIsItemPublicPurchasedFromBuffer(statsBuffer, itemIndex);
	}
	ddlState_t searchState;
	if (challengeRow->maxVal && BG_UnlockablesGetStatPathForChallenge(&searchState, challengeRow, itemIndex) &&
	    DDL_GetUInt(&searchState, statsBuffer) < challengeRow->maxVal)
		return true;
	return ChallengeLockedByXPGroup(controllerIndex, challengeRow);
}

// The end of the next two: a challenge that is done because its item is unlocked is recorded as unlocked, which it
// then stays.
static void RecordUnlocked(ControllerIndex_t controllerIndex, const emblemChallengeLookup_t *challengeLookup,
                           ddlState_t *unlockedState, const char *func, int line)
{
	if (!challengeLookup)
		return;
	const challengeTableRow_t *challengeRow = CL_GetChallengeRowByIndex(challengeLookup->challengeIndex);
	if (challengeRow && challengeRow->isItemUnlocked)
		DDL_SetUInt(unlockedState, 1,
		            Store_GetStatsBuffer(controllerIndex, BG_UNLOCKABLE_ITEMS_MP_CPP, func, line, STATS_LOCATION_NORMAL));
}

// 009598F0  bgame/bg_unlockable_items_mp.cpp:3898 (14063A750)
bool BG_UnlockablesEmblemLockedByChallenge(ControllerIndex_t controllerIndex, int emblemIndex)
{
	emblemChallengeLookup_t *challengeLookup = BG_EmblemGetChallengeLookup((short)emblemIndex);
	if (!LiveStorage_StatsReadyToWrite(controllerIndex))
		return true;
	ddlState_t searchState;
	if (!DDL_MoveTo(&s_playerStatsRootState, &searchState, 4, "emblemStats", "icons", va("%d", emblemIndex), "unlocked"))
		return true;
	if (DDL_GetUInt(&searchState,
	                Store_GetStatsBuffer(controllerIndex, BG_UNLOCKABLE_ITEMS_MP_CPP,
	                                     "BG_UnlockablesEmblemLockedByChallenge", 0xF95, STATS_LOCATION_NORMAL)))
		return false;
	if (BG_UnlockablesEmblemOrBackingLockedByChallenge(controllerIndex, challengeLookup, false))
		return true;
	RecordUnlocked(controllerIndex, challengeLookup, &searchState, "BG_UnlockablesEmblemLockedByChallenge", 0xFA1);
	return false;
}

// 00959A10  bgame/bg_unlockable_items_mp.cpp:3936 (14063A9D0)
// A background that comes with a micro-transaction has no challenge (the server doesn't test that). For another
// player the "unlocked" records read and written are still this controller's own.
bool BG_UnlockablesEmblemBackingLockedByChallenge(ControllerIndex_t controllerIndex, int backingIndex, bool otherPlayer)
{
	const short id = (short)backingIndex;
	if (id >= 0 && id < s_emblemSet->backgroundCount && s_emblemSet->backgrounds[id].mtxIndex != -1)
		return false;
	emblemChallengeLookup_t *challengeLookup = BG_EmblemBackingGetChallengeLookup(id);
	ddlState_t searchState;
	if (!DDL_MoveTo(&s_playerStatsRootState, &searchState, 4, "emblemStats", "backgrounds", va("%d", backingIndex),
	                "unlocked"))
		return true;
	if (DDL_GetUInt(&searchState,
	                Store_GetStatsBuffer(controllerIndex, BG_UNLOCKABLE_ITEMS_MP_CPP,
	                                     "BG_UnlockablesEmblemBackingLockedByChallenge", 0xFBC, STATS_LOCATION_NORMAL)))
		return false;
	if (BG_UnlockablesEmblemOrBackingLockedByChallenge(controllerIndex, challengeLookup, otherPlayer))
		return true;
	RecordUnlocked(controllerIndex, challengeLookup, &searchState, "BG_UnlockablesEmblemBackingLockedByChallenge", 0xFC8);
	return false;
}

// 00959EF0  bgame/bg_unlockable_items_mp.cpp:4109 (14063AE30)
void BG_UnlockablesClearItemNew(ControllerIndex_t controllerIndex, int itemIndex)
{
	if (!BG_UnlockablesIsItemNew(controllerIndex, itemIndex) || !BG_UnlockablesGetItemInfo(itemIndex))
		return;
	ddlState_t searchState;
	if (!DDL_MoveTo(&s_playerStatsRootState, &searchState, 3, "itemStats", va("%d", itemIndex), "markedOld"))
		return;
	unsigned char *buffer = Store_GetStatsBuffer(controllerIndex, BG_UNLOCKABLE_ITEMS_MP_CPP,
	                                             "BG_UnlockablesClearItemNew", 0x1066, STATS_LOCATION_NORMAL);
	DDL_SetUInt(&searchState, 1, buffer);
}

// 009572C0  bgame/bg_unlockable_items_mp.cpp:4449 (inlined)
static int BG_UnlockablesGetDefaultItem(int loadoutSlot)
{
	return (unsigned int)loadoutSlot < LOADOUTSLOT_COUNT ? s_unlockableItems.defaultItems[loadoutSlot] : 0;
}

// 0095A1B0  bgame/bg_unlockable_items_mp.cpp:4411 (14063B690)
// equipDefaultItemToSlot <class> <slot name>
void BG_UnlockablesEquipDefaultItemToSlotCmd()
{
	if (Cmd_Argc() < 3)
		return;
	const loadoutClass_t customClass = (loadoutClass_t)atoi(Cmd_Argv(1));
	const char *slotName = Cmd_Argv(2);
	const int loadoutSlot = BG_UnlockablesGetLoadoutSlotFromString(slotName);
	if (loadoutSlot == -1)
		return;
	const CACRoot cacRoot = BG_UnlockablesGetLocalCACRoot(CONTROLLER_INDEX_0, customClass);
	BG_UnlockablesEquipClassToSlot(cacRoot, customClass, BG_UnlockablesGetDefaultItem(loadoutSlot), slotName);
}

// 009581C0  bgame/bg_unlockable_items_mp.cpp:5389 (14063D850)
// buildItemListForGroupForWeaponTable <group>
void BG_UnlockablesBuildItemListForGroupForWeaponTableCmd()
{
	if (Cmd_Argc() < 2)
		return;
	BG_UnlockablesBuildItemListForGroupForWeaponTable((itemGroup_t)atoi(Cmd_Argv(1)));
}

// 0095A500  bgame/bg_unlockable_items_mp.cpp:5407 (inlined)
static int BG_UnlockablesBuildItemListForGroupName(ControllerIndex_t controllerIndex, const char *groupName)
{
	s_unlockableItems.numItemsInSlot = 0;
	if (groupName)
	{
		const int group = FindEntryInList(groupName, s_itemGroupNames, ITEMGROUP_COUNT);
		if (group != -1)
			s_unlockableItems.numItemsInSlot = BG_UnlockablesBuildItemListForGroup((itemGroup_t)group);
	}
	s_unlockableItems.numPurchasedItemsInSlot = BG_UnlockablesGetNumPurchasedItemsInCurrentList(controllerIndex);
	qsort(s_unlockableItems.itemsInSlot, s_unlockableItems.numItemsInSlot, sizeof(s_unlockableItems.itemsInSlot[0]),
	      BG_UnlockablesCompareItemsBySortKey);
	return s_unlockableItems.numItemsInSlot;
}

// 0095A5C0  bgame/bg_unlockable_items_mp.cpp:5431 (14063D8A0)
// buildItemListForGroupName <group name>
void BG_UnlockablesBuildItemListForGroupNameCmd()
{
	if (Cmd_Argc() < 2)
		return;
	BG_UnlockablesBuildItemListForGroupName(CONTROLLER_INDEX_0, Cmd_Argv(1));
}

// 00958200  bgame/bg_unlockable_items_mp.cpp:5538 (inlined)
static void BG_UnlockablesCopyClassSection(const CACRoot &cacRoot, const char *sectionName, unsigned int classToCopy,
                                           unsigned int classToReplace)
{
	ddlState_t searchState;
	ddlState_t searchStateDest;
	if (DDL_MoveTo(cacRoot.rootState, &searchState, 2, sectionName, va("%d", classToCopy)) &&
	    DDL_MoveTo(cacRoot.rootState, &searchStateDest, 2, sectionName, va("%d", classToReplace)))
		DDL_BitwiseCopy(&searchState, &searchStateDest, cacRoot.buffer, cacRoot.buffer);
}

// 00958270  bgame/bg_unlockable_items_mp.cpp:5550 (14063DB10)
// copyclass <class to copy> <class to replace>
void BG_UnlockablesCopyClassCmd()
{
	if (Cmd_Argc() < 3)
		return;
	const int classToCopy = atoi(Cmd_Argv(1));
	const int classToReplace = atoi(Cmd_Argv(2));
	if (classToCopy == -1 || classToReplace == -1)
		return;
	const CACRoot cacRoot = BG_UnlockablesGetLocalCACRoot(CONTROLLER_INDEX_0, (loadoutClass_t)classToCopy);
	BG_UnlockablesCopyClassSection(cacRoot, "customclass", classToCopy, classToReplace);
	BG_UnlockablesCopyClassSection(cacRoot, "customclassName", classToCopy, classToReplace);
	BG_UnlockablesCopyClassSection(cacRoot, "primarygrenadeStatus", classToCopy, classToReplace);
	BG_UnlockablesCopyClassSection(cacRoot, "specialgrenadeStatus", classToCopy, classToReplace);
}

extern const dvar_t *tu8_useClassSets;
extern const dvar_t *tu_allowDLCWeaponsByOwnership;
extern const dvar_t *tu7_itemOptionLockedByChallengeCheck;
extern const dvar_t *tu7_itemOptionLockedByChallengeResult;
extern const ddlDef_t *g_classSetsDDL;
extern bool s_ffotdProcessed;  // live_storage_pub.cpp: LiveStorage_DoWeHaveFFOTD's (name made up)
extern int s_lastItemIndex;    // BG_UnlockablesGetItemIndexFromName's lastItem
extern "C" int CL_GetMaxPrestige();
challengeTableRow_t *CL_FindChallegeRowForWeaponOption(int itemIndex, int weaponOption);
void LiveStats_TrackSpending(ControllerIndex_t controllerIndex, int currencyAmount, int what, int index);
void DDL_ZeroState(ddlState_t *state, unsigned char *buffer);

enum msgLocErrType_t
{
	LOCMSG_SAFE = 0,
	LOCMSG_NOERR = 1,
};
const char *SEH_LocalizeTextMessage(const char *pszInputBuffer, const char *pszMessageType, msgLocErrType_t errType);

// live/live_doublexp.cpp's: which promotions each controller is in
extern struct doubleXPData_t
{
	unsigned int controllerGroups[1];
} s_doubleXPData;

void BG_UnlockablesZeroClassSet(ControllerIndex_t controllerIndex, const ddlState_t *classSetsState);
void BG_UnlockablesCopyToClassSet(ControllerIndex_t controllerIndex, const CACRoot &cacRoot,
                                  const ddlState_t *classSetsState, int classSetIndex);
void BG_UnlockablesSetClassSetNameFromLocStringCmdInternal(ControllerIndex_t controllerIndex,
                                                           const ddlState_t *classSetState);

// 00955790  bgame/bg_unlockable_items_mp.cpp:1395 (inlined): the Store's is the same test
static bool BG_UnlockablesAllItemsFree() { return BG_UnlockablesAllItemsUnlocked(); }

// 00857830  ddl/ddl_api.cpp:1000 (inlined): to the next element of an array
static int DDL_IterateNext(const ddlState_t *searchState, ddlState_t *resultState)
{
	const ddlMemberDef_t *member = searchState->member;
	if (member->arraySize <= 1 || searchState->arrayIndex + 1 >= member->arraySize)
		return 0;
	*resultState = *searchState;
	if (searchState->arrayIndex != -1)
		resultState->absoluteOffset += member->size / member->arraySize;
	++resultState->arrayIndex;
	return 1;
}

// 008E4140, 008E4F70  live/live_storage.cpp:545, 1631 (inlined)
static unsigned char *LiveStorage_GetClassSetsBuffer(ControllerIndex_t controllerIndex)
{
	return controllerNetworkData[controllerIndex].classSets.classSetsBuffer;
}
static void LiveStorage_SetClassSetsWriteNeeded(ControllerIndex_t controllerIndex)
{
	controllerNetworkData[controllerIndex].classSets.classSetsWriteNeeded = true;
}

// live/live_stats.cpp's roots of the custom classes (inlined)
#define LIVE_STATS_CPP "d:\\workspace\\outrun\\t6\\pc\\dev\\code\\src\\live\\live_stats.cpp"
// 008D81F0  live/live_stats.cpp:8076
static CACRoot LiveStats_GetCACRoot(ControllerIndex_t controllerIndex)
{
	ddlState_t *rootState = Com_GameMode_IsMode(GAMEMODE_LEAGUE_MATCH)    ? &g_statsLeagueCacState
	                        : Com_GameMode_IsMode(GAMEMODE_PRIVATE_MATCH) ? &g_statsCustomMatchCacState
	                                                                      : &g_statsCacState;
	return {Store_GetStatsBuffer(controllerIndex, LIVE_STATS_CPP, "LiveStats_GetCACRoot", 0x1FB9, STATS_LOCATION_NORMAL),
	        rootState};
}

// 00958C70  bgame/bg_unlockable_items_mp.cpp:297 (140635380): a cell of the item's row in mp/statstable.csv
const char *BG_UnlockablesGetColStringForItemIndex(int itemIndex, int column)
{
	const itemInfo_t *itemInfo = BG_UnlockablesGetItemInfo(itemIndex);
	if (!itemInfo)
		return nullptr;
	const StringTable *table = StringTable_GetCoreAsset(CORE_TABLE_STATS, "mp/statstable.csv");
	if (!table)
		return nullptr;
	return StringTable_GetColumnValueForRow(table, itemInfo->row, column);
}

// 00955450  bgame/bg_unlockable_items_mp.cpp:931 (140636190)
itemGroup_t BG_UnlockablesGetItemGroupFromName(const char *groupName)
{
	return groupName ? (itemGroup_t)FindEntryInList(groupName, s_itemGroupNames, ITEMGROUP_COUNT) : ITEMGROUP_INVALID;
}

// 00955470  bgame/bg_unlockable_items_mp.cpp:936 (140636210)
int BG_UnlockablesGetClassIndexFromName(const char *className)
{
	return className ? FindEntryInList(className, s_defaultClassNames, TOTAL_CLASS_COUNT) : -1;
}

// 00956080  bgame/bg_unlockable_items_mp.cpp:2128 (140637A90): there is none for no prestige, so it counts as spent
bool BG_UnlockablesIsPrestigeTokenSpent(unsigned char *buffer, int pLevel)
{
	ddlState_t searchState;
	if (pLevel <= 0 ||
	    !DDL_MoveTo(&s_playerStatsRootState, &searchState, 3, "prestigeTokens", va("%d", pLevel), "tokenSpent"))
		return true;
	return DDL_GetUInt(&searchState, buffer) != 0;
}

// 00956310  bgame/bg_unlockable_items_mp.cpp:2223 (140637D20): unlocked for good with a prestige's token
bool BG_UnlockablesIsItemPermanentlyUnlockedFromBuffer(unsigned char *buffer, int itemIndex)
{
	const int pLevel = LiveStats_GetPlayerStatByKeyFromBuffer(MP_PLAYERSTATSKEY_PLEVEL, buffer);
	const int maxPrestige = CL_GetMaxPrestige();
	const int count = pLevel < maxPrestige ? pLevel : maxPrestige;
	for (int i = 1; i <= count; ++i)
	{
		ddlState_t searchState;
		if (DDL_MoveTo(&s_playerStatsRootState, &searchState, 3, "prestigeTokens", va("%d", i), "itemUnlocked") &&
		    (int)DDL_GetUInt(&searchState, buffer) == itemIndex)
			return true;
	}
	return false;
}

// 00956440  bgame/bg_unlockable_items_mp.cpp:2308 (140638010)
bool BG_UnlockablesIsItemDLCAvailable(ControllerIndex_t controllerIndex, int itemIndex)
{
	const itemInfo_t *itemInfo = BG_UnlockablesGetItemInfo(itemIndex);
	if (!itemInfo || !itemInfo->dlcIndex)
		return true;
	if (Store_DvarGetBool(tu_allowDLCWeaponsByOwnership) && s_ffotdProcessed)
	{
		if (!Content_OwnsAnyByMask(controllerIndex, store_contentPacks[itemInfo->dlcIndex].flags | CONTENT_ANY_PACK))
			return false;
	}
	return ((store_contentPacks[itemInfo->dlcIndex].flags | CONTENT_ANY_PACK) & Content_GetEnabledContentPacks()) != 0;
}

// 0095CB30  bgame/bg_unlockable_items_mp.cpp:2799 (140639040), BG_UnlockablesSpendUnlocks (00410A80) inlined
void BG_UnlockablesPurchaseItem(ControllerIndex_t controllerIndex, int itemIndex, int cost)
{
	const itemInfo_t *itemInfo = BG_UnlockablesGetItemInfo(itemIndex);
	if (BG_UnlockablesIsItemPurchased(controllerIndex, itemIndex) || !itemInfo ||
	    BG_UnlockablesIsItemLocked(controllerIndex, itemIndex))
		return;
	const int unlockIndex = (unsigned int)itemInfo->group < ITEMGROUP_COUNT
	                            ? s_unlockableItemsShared.itemGroupToUnlock[itemInfo->group]
	                            : -1;
	if (BG_UnlockablesGetCurrentUnlocks(controllerIndex, unlockIndex) < cost ||
	    !BG_UnlockablesSetItemPurchased(controllerIndex, itemIndex, true))
		return;
	char unlockIndexString[12];
	ddlState_t searchState;
	I_itoa(unlockIndex, unlockIndexString, sizeof(unlockIndexString));
	if (unlockIndexString[0] && DDL_MoveTo(&g_statsUnlocksState, &searchState, 1, unlockIndexString))
	{
		const int unlocks = BG_UnlockablesGetCurrentUnlocks(controllerIndex, unlockIndex);
		DDL_SetInt(&searchState, unlocks - cost,
		           Store_GetStatsBuffer(controllerIndex,
		                                "d:\\workspace\\outrun\\t6\\pc\\dev\\code\\src\\bgame\\bg_unlockable_items.cpp",
		                                "BG_UnlockablesSpendUnlocks", 0xE2, STATS_LOCATION_NORMAL));
	}
	LiveStats_TrackSpending(controllerIndex, cost, 5, itemIndex);
}

// 00956640  bgame/bg_unlockable_items_mp.cpp:2839 (140639250)
// Everything is, at the highest prestige; what costs nothing is once its rank is reached.
bool BG_UnlockablesIsItemPublicPurchasedFromBuffer(unsigned char *buffer, int itemIndex)
{
	if (LiveStats_GetPlayerStatByKeyFromBuffer(MP_PLAYERSTATSKEY_PLEVEL, buffer) == CL_GetMaxPrestige() ||
	    BG_UnlockablesIsItemPermanentlyUnlockedFromBuffer(buffer, itemIndex))
		return true;
	const int rank = CL_GetRankForXp(LiveStats_GetPlayerStatByKeyFromBuffer(MP_PLAYERSTATSKEY_RANKXP, buffer));
	const itemInfo_t *itemInfo = BG_UnlockablesGetItemInfo(itemIndex);
	if (!itemInfo || itemInfo->unlockLevel > rank)
		return false;
	if (itemInfo->cost <= 0)
		return true;
	ddlState_t searchState;
	if (!DDL_MoveTo(&s_playerStatsRootState, &searchState, 3, "itemStats", va("%d", itemIndex), "purchased"))
		return false;
	return DDL_GetUInt(&searchState, buffer) != 0;
}

// 009592D0  bgame/bg_unlockable_items_mp.cpp:2907 (1406393D0)
bool BG_UnlockablesIsItemPurchased(ControllerIndex_t controllerIndex, int itemIndex)
{
	if (BG_UnlockablesAllItemsFree())
		return true;
	if (BG_UnlockablesIsItemLocked(controllerIndex, itemIndex))
		return false;
	unsigned char *buffer = Store_GetStatsBuffer(controllerIndex, BG_UNLOCKABLE_ITEMS_MP_CPP,
	                                             "BG_UnlockablesIsItemPurchased", 0xBB0, STATS_LOCATION_NORMAL);
	if (!buffer)
		return false;
	return BG_UnlockablesAllItemsFree() || BG_UnlockablesIsItemPublicPurchasedFromBuffer(buffer, itemIndex);
}

// 00959350  bgame/bg_unlockable_items_mp.cpp:2930 (140639500)
bool BG_UnlockablesIsItemDualWieldPurchased(ControllerIndex_t controllerIndex, int itemIndex)
{
	if (BG_UnlockablesAllItemsFree())
		return true;
	const itemInfo_t *itemInfo = BG_UnlockablesGetItemInfo(itemIndex);
	if (!itemInfo || itemInfo->dwIndex == -1 || BG_UnlockablesIsItemLocked(controllerIndex, itemInfo->dwIndex))
		return false;
	if (itemInfo->dwCost == 0)
		return true;
	ddlState_t searchState;
	if (!DDL_MoveTo(&s_playerStatsRootState, &searchState, 3, "itemStats", va("%d", itemInfo->dwIndex), "purchased"))
		return false;
	unsigned char *buffer = Store_GetStatsBuffer(controllerIndex, BG_UNLOCKABLE_ITEMS_MP_CPP,
	                                             "BG_UnlockablesIsItemDualWieldPurchased", 0xBE0, STATS_LOCATION_NORMAL);
	return DDL_GetUInt(&searchState, buffer) != 0;
}

// 00956B40  bgame/bg_unlockable_items_mp.cpp:3299 (1406399C0)
bool BG_UnlockablesIsItemAttachmentLockedFromBuffer(unsigned char *statsBuffer, int itemIndex, int attachmentNum)
{
	if (BG_UnlockablesAllItemsFree())
		return false;
	if (BG_UnlockablesIsItemLockedFromBuffer(statsBuffer, itemIndex))
		return true;
	if (!BG_UnlockablesAllItemsFree() && !BG_UnlockablesIsItemPublicPurchasedFromBuffer(statsBuffer, itemIndex))
		return true;
	const itemInfo_t *itemInfo = BG_UnlockablesGetItemInfo(itemIndex);
	if (!itemInfo || attachmentNum >= itemInfo->numAttachments[0])
		return true;
	const int attachmentXP =
	    itemInfo->attachments[attachmentNum]
	        ? s_unlockableItems.gunLevelRows[itemInfo->gunLevelIndex[attachmentNum]].targetXP
	        : 0;
	return BG_UnlockablesGetGunXPFromBuffer(statsBuffer, itemIndex) < attachmentXP;
}

// 0068ECE0  live/live_doublexp.cpp:153 (inlined). Asks whether the user is signed in, and does nothing with it: the
// message it was for is gone.
static unsigned int Live_DoubleXPGetGroupMaskForController(ControllerIndex_t controllerIndex)
{
	Live_IsUserSignedInToDemonware(controllerIndex);
	const unsigned int groups = s_doubleXPData.controllerGroups[controllerIndex];
	return groups ? groups : 1;
}

// 00956ED0  bgame/bg_unlockable_items_mp.cpp:3680 (14063A140)
bool ChallengeLockedByXPGroup(ControllerIndex_t controllerIndex, challengeTableRow_t *challengeRow)
{
	const unsigned int groups = Live_DoubleXPGetGroupMaskForController(controllerIndex);
	return challengeRow->xPGroupMask && !(groups & challengeRow->xPGroupMask);
}

// 00956F00  bgame/bg_unlockable_items_mp.cpp:3687 (14063A1D0)
// A group's challenge counts with the item's group for its index. For a downloadable weapon, option 15 has to be
// unlocked too.
bool BG_UnlockablesItemOptionLockedByChallenge(ControllerIndex_t controllerIndex, int itemIndex, int optionIndex)
{
	challengeTableRow_t *challengeRow = CL_FindChallegeRowForWeaponOption(itemIndex, optionIndex);
	if (!challengeRow)
		return false;
	if (challengeRow->type == 3)
	{
		const itemInfo_t *itemInfo = BG_UnlockablesGetItemInfo(itemIndex);
		if (itemInfo && itemInfo->dlcIndex && BG_UnlockablesItemOptionLockedByChallenge(controllerIndex, itemIndex, 15))
			return true;
		itemInfo = BG_UnlockablesGetItemInfo(itemIndex);
		itemIndex = itemInfo ? itemInfo->group : -1;
	}
	if (Store_DvarGetBool(tu7_itemOptionLockedByChallengeCheck) && !LiveStorage_StatsReadyToWrite(controllerIndex))
		return Store_DvarGetBool(tu7_itemOptionLockedByChallengeResult);
	ddlState_t searchState;
	if (challengeRow->maxVal && BG_UnlockablesGetStatPathForChallenge(&searchState, challengeRow, itemIndex) &&
	    DDL_GetUInt(&searchState, Store_GetStatsBuffer(controllerIndex, BG_UNLOCKABLE_ITEMS_MP_CPP,
	                                                   "BG_UnlockablesItemOptionLockedByChallenge", 0xED2,
	                                                   STATS_LOCATION_NORMAL)) < challengeRow->maxVal)
		return true;
	return ChallengeLockedByXPGroup(controllerIndex, challengeRow);
}

// 00959B00  bgame/bg_unlockable_items_mp.cpp:3975 (14063AC50): the last one found is tried first
int BG_UnlockablesGetItemIndexFromName(const char *itemName)
{
	enum { STATS_COLUMN_NAME = 3 };
	if (!itemName || !*itemName)
		return -1;
	const int hash = Com_HashString(itemName);
	if (s_lastItemIndex != -1 && s_unlockableItems.itemTable[s_lastItemIndex].nameHash == hash &&
	    BG_UnlockablesGetColStringForItemIndex(s_lastItemIndex, STATS_COLUMN_NAME) &&
	    !I_stricmp(BG_UnlockablesGetColStringForItemIndex(s_lastItemIndex, STATS_COLUMN_NAME), itemName))
		return s_lastItemIndex;
	for (int i = 0; i <= s_unlockableItems.maxItem; ++i)
	{
		const itemInfo_t *itemInfo = &s_unlockableItems.itemTable[i];
		if (!itemInfo->isValid || itemInfo->nameHash != hash)
			continue;
		const char *name = BG_UnlockablesGetColStringForItemIndex(i, STATS_COLUMN_NAME);
		if (name && !I_stricmp(name, itemName))
		{
			s_lastItemIndex = i;
			return i;
		}
	}
	return -1;
}

// 00959D00  bgame/bg_unlockable_items_mp.cpp:4036 (14063AD70)
int BG_UnlockablesGetItemIndexFromRef(const char *itemRef)
{
	enum { STATS_COLUMN_REF = 4 };
	if (!itemRef || !*itemRef)
		return -1;
	const int hash = Com_HashString(itemRef);
	for (int i = 0; i <= s_unlockableItems.maxItem; ++i)
	{
		const itemInfo_t *itemInfo = &s_unlockableItems.itemTable[i];
		if (!itemInfo->isValid || itemInfo->refHash != hash)
			continue;
		const char *ref = BG_UnlockablesGetColStringForItemIndex(i, STATS_COLUMN_REF);
		if (ref && !I_stricmp(ref, itemRef))
			return i;
	}
	return -1;
}

// 00957110  bgame/bg_unlockable_items_mp.cpp:4187 (14063B180): a weapon takes nothing over from the last one there
void BG_UnlockablesEquipClassSpecialPropertiesToSlot(const CACRoot &cacRoot, loadoutClass_t customClass, int,
                                                     const char *loadoutName)
{
	if (I_stricmp(loadoutName, "primary") && I_stricmp(loadoutName, "secondary"))
		return;
	for (int i = 1; i <= 3; ++i)
		BG_UnlockablesEquipClassToSlot(cacRoot, customClass, 0, va("%sattachment%d", loadoutName, i));
	BG_UnlockablesEquipClassToSlot(cacRoot, customClass, 0, va("%scamo", loadoutName));
	BG_UnlockablesEquipClassToSlot(cacRoot, customClass, 0, va("%sreticle", loadoutName));
	BG_UnlockablesEquipClassToSlot(cacRoot, customClass, 0, va("%sreticlecolor", loadoutName));
	BG_UnlockablesEquipClassToSlot(cacRoot, customClass, 0, va("%slens", loadoutName));
	BG_UnlockablesEquipClassToSlot(cacRoot, customClass, 0, va("%stag", loadoutName));
	BG_UnlockablesEquipClassToSlot(cacRoot, customClass, 0, va("%semblem", loadoutName));
}

// 00957240  bgame/bg_unlockable_items_mp.cpp:4356 (14063B460)
int BG_UnlockablesGetLocalEquippedItemInSlot(ControllerIndex_t controllerIndex, loadoutClass_t customClass,
                                             const char *loadoutName)
{
	const CACRoot cacRoot = BG_UnlockablesGetLocalCACRoot(controllerIndex, customClass);
	const int loadoutSlot = BG_UnlockablesGetLoadoutSlotFromString(loadoutName);
	return loadoutSlot == -1 ? -1 : BG_UnlockablesGetLoadoutItem(cacRoot, customClass, loadoutSlot);
}

// 0095A110  bgame/bg_unlockable_items_mp.cpp:4387 (14063B4F0), BG_UnlockablesEquipClass inlined
// equipclass <class> <item name>
void BG_UnlockablesEquipClassCmd()
{
	if (Cmd_Argc() < 3)
		return;
	const loadoutClass_t customClass = (loadoutClass_t)atoi(Cmd_Argv(1));
	const int itemIndex = BG_UnlockablesGetItemIndexFromName(Cmd_Argv(2));
	if (itemIndex == -1 || !BG_UnlockablesIsItemPurchased(CONTROLLER_INDEX_0, itemIndex))
		return;
	const itemInfo_t *itemInfo = BG_UnlockablesGetItemInfo(itemIndex);
	if (!itemInfo || (unsigned int)itemInfo->loadoutSlot >= LOADOUTSLOT_COUNT)
		return;
	const char *loadoutName = s_loadoutNames[itemInfo->loadoutSlot];
	if (!loadoutName)
		return;
	const CACRoot cacRoot = BG_UnlockablesGetLocalCACRoot(CONTROLLER_INDEX_0, customClass);
	BG_UnlockablesEquipClassToSlot(cacRoot, customClass, itemIndex, loadoutName);
}

// 00957320  bgame/bg_unlockable_items_mp.cpp:4466 (inlined, for every slot)
static void BG_UnlockablesEquipDefaultClass(const CACRoot &cacRoot, loadoutClass_t customClass, int defaultClass)
{
	for (int loadoutSlot = 0; loadoutSlot < LOADOUTSLOT_COUNT; ++loadoutSlot)
	{
		int itemIndex = s_unlockableItems.defaultClassLoadouts[defaultClass][loadoutSlot];
		if (itemIndex == -1)
			itemIndex = BG_UnlockablesGetDefaultItem(loadoutSlot);
		if (s_loadoutNames[loadoutSlot])
			BG_UnlockablesSetLoadoutItem(cacRoot, customClass, loadoutSlot, itemIndex);
	}
}

// 00957430  bgame/bg_unlockable_items_mp.cpp:4488 (14063B820), LiveStats_GetCustomMatchCACRoot (008D8240) inlined
// <class> <default class name>
void BG_UnlockablesEquipDefaultCustomMatchClassCmd()
{
	if (Cmd_Argc() < 3)
		return;
	const loadoutClass_t customClass = (loadoutClass_t)atoi(Cmd_Argv(1));
	const int defaultClass = BG_UnlockablesGetClassIndexFromName(Cmd_Argv(2));
	if (defaultClass == -1)
		return;
	const CACRoot cacRoot = {Store_GetStatsBuffer(CONTROLLER_INDEX_0, LIVE_STATS_CPP, "LiveStats_GetCustomMatchCACRoot",
	                                              0x1FC8, STATS_LOCATION_NORMAL),
	                         &g_statsCustomMatchCacState};
	BG_UnlockablesEquipDefaultClass(cacRoot, customClass, defaultClass);
}

// 009574E0  bgame/bg_unlockable_items_mp.cpp:4513 (14063B9F0), LiveStats_GetLeagueCACRoot (008D8280) inlined
void BG_UnlockablesEquipDefaultLeagueClassCmd()
{
	if (Cmd_Argc() < 3)
		return;
	const loadoutClass_t customClass = (loadoutClass_t)atoi(Cmd_Argv(1));
	const int defaultClass = BG_UnlockablesGetClassIndexFromName(Cmd_Argv(2));
	if (defaultClass == -1)
		return;
	const CACRoot cacRoot = {Store_GetStatsBuffer(CONTROLLER_INDEX_0, LIVE_STATS_CPP, "LiveStats_GetLeagueCACRoot",
	                                              0x1FCD, STATS_LOCATION_NORMAL),
	                         &g_statsLeagueCacState};
	BG_UnlockablesEquipDefaultClass(cacRoot, customClass, defaultClass);
}

// 009576B0  bgame/bg_unlockable_items_mp.cpp:4593 (14063BE50), BG_UnlockablesZeroClassSetCmdInternal (009577E0) inlined
// Clears a set of custom classes and names them CLASS_SLOT1 on.
void BG_UnlockablesZeroClassSet(ControllerIndex_t controllerIndex, const ddlState_t *classSetsState)
{
	if (!Store_DvarGetBool(tu8_useClassSets))
		return;
	const int classSetIndex = atoi(Cmd_Argv(1));
	if (Cmd_Argc() < 2)
		return;
	ddlState_t classState;
	ddlState_t classNameState;
	if (!DDL_MoveTo(classSetsState, &classState, 3, va("%d", classSetIndex), "customclass", "0") ||
	    !DDL_MoveTo(classSetsState, &classNameState, 3, va("%d", classSetIndex), "customClassName", "0"))
		return;
	int slot = 1;
	do
	{
		DDL_ZeroState(&classState, LiveStorage_GetClassSetsBuffer(controllerIndex));
		const char *name = SEH_LocalizeTextMessage(va("CLASS_SLOT%d", slot++), "class set name string", LOCMSG_NOERR);
		if (name && *name)
			DDL_SetString(&classNameState, name, LiveStorage_GetClassSetsBuffer(controllerIndex));
	} while (DDL_IterateNext(&classState, &classState) && DDL_IterateNext(&classNameState, &classNameState));
}

// 00957960  bgame/bg_unlockable_items_mp.cpp:4718 (14063C4E0): the player's custom classes and their names
void BG_UnlockablesCopyToClassSet(ControllerIndex_t controllerIndex, const CACRoot &cacRoot,
                                  const ddlState_t *classSetsState, int classSetIndex)
{
	if (!Store_DvarGetBool(tu8_useClassSets))
		return;
	ddlState_t cacClassState;
	ddlState_t cacClassNameState;
	ddlState_t setClassState;
	ddlState_t setClassNameState;
	if (!DDL_MoveTo(cacRoot.rootState, &cacClassState, 2, "customclass", "0") ||
	    !DDL_MoveTo(cacRoot.rootState, &cacClassNameState, 2, "customClassName", "0") ||
	    !DDL_MoveTo(classSetsState, &setClassState, 3, va("%d", classSetIndex), "customclass", "0") ||
	    !DDL_MoveTo(classSetsState, &setClassNameState, 3, va("%d", classSetIndex), "customClassName", "0"))
		return;
	do
	{
		DDL_BitwiseCopy(&cacClassState, &setClassState, cacRoot.buffer, LiveStorage_GetClassSetsBuffer(controllerIndex));
		DDL_BitwiseCopy(&cacClassNameState, &setClassNameState, cacRoot.buffer,
		                LiveStorage_GetClassSetsBuffer(controllerIndex));
	} while (DDL_IterateNext(&cacClassState, &cacClassState) && DDL_IterateNext(&cacClassNameState, &cacClassNameState) &&
	         DDL_IterateNext(&setClassState, &setClassState) && DDL_IterateNext(&setClassNameState, &setClassNameState));
	LiveStorage_SetClassSetsWriteNeeded(controllerIndex);
}

// 00957CA0  bgame/bg_unlockable_items_mp.cpp:4820 (14063CD00)
void BG_UnlockablesSetClassSetNameFromLocStringCmdInternal(ControllerIndex_t controllerIndex,
                                                           const ddlState_t *classSetState)
{
	if (!Store_DvarGetBool(tu8_useClassSets) || Cmd_Argc() != 3)
		return;
	const int classSetIndex = atoi(Cmd_Argv(1));
	const char *name = SEH_LocalizeTextMessage(Cmd_Argv(2), "class set name string", LOCMSG_NOERR);
	if (!name || !*name)
		return;
	ddlState_t classSetNameState;
	if (!DDL_MoveTo(classSetState, &classSetNameState, 2, va("%d", classSetIndex), "classSetName"))
		return;
	DDL_SetString(&classSetNameState, name, LiveStorage_GetClassSetsBuffer(controllerIndex));
	LiveStorage_SetClassSetsWriteNeeded(controllerIndex);
}

// name made up: the start of the commands below, inline in the server's too
static bool MoveToClassSets(ddlState_t *classSetsState, const char *name)
{
	if (!Store_DvarGetBool(tu8_useClassSets))
		return false;
	ddlState_t classSetsRoot;
	DDL_Reset(&classSetsRoot, g_classSetsDDL);
	return DDL_MoveTo(&classSetsRoot, classSetsState, 1, name) != 0;
}

// 00957AF0  bgame/bg_unlockable_items_mp.cpp:4751 (inlined)
static void BG_UnlockablesCopyToClassSetCmdInternal(ControllerIndex_t controllerIndex, const CACRoot &cacRoot,
                                                    const ddlState_t &classSetsState)
{
	if (!Store_DvarGetBool(tu8_useClassSets))
		return;
	const int classSetIndex = atoi(Cmd_Argv(1));
	if (Cmd_Argc() >= 2)
		BG_UnlockablesCopyToClassSet(controllerIndex, cacRoot, &classSetsState, classSetIndex);
}

// The three kinds of match have a command each to clear, copy to and name a class set: 00957840, 009578A0, 00957900,
// 00957B50, 00957BC0, 00957C30, 00957DE0, 00957E40 and 00957EA0  bgame/bg_unlockable_items_mp.cpp:4633 to 4888
void BG_UnlockablesZeroPublicMatchClassSetCmd()  // (14063C0E0)
{
	ddlState_t classSetsState;
	if (MoveToClassSets(&classSetsState, "publicMatchClassSets"))
		BG_UnlockablesZeroClassSet(CONTROLLER_INDEX_0, &classSetsState);
}
void BG_UnlockablesZeroCustomMatchClassSetCmd()  // (14063C160)
{
	ddlState_t classSetsState;
	if (MoveToClassSets(&classSetsState, "customMatchClassSets"))
		BG_UnlockablesZeroClassSet(CONTROLLER_INDEX_0, &classSetsState);
}
void BG_UnlockablesZeroLeagueMatchClassSetCmd()  // (14063C1E0)
{
	ddlState_t classSetsState;
	if (MoveToClassSets(&classSetsState, "leagueMatchClassSets"))
		BG_UnlockablesZeroClassSet(CONTROLLER_INDEX_0, &classSetsState);
}
void BG_UnlockablesCopyToPublicMatchClassSetCmd()  // (14063C790)
{
	ddlState_t classSetsState;
	if (MoveToClassSets(&classSetsState, "publicMatchClassSets"))
		BG_UnlockablesCopyToClassSetCmdInternal(CONTROLLER_INDEX_0, LiveStats_GetCACRoot(CONTROLLER_INDEX_0), classSetsState);
}
void BG_UnlockablesCopyToCustomMatchClassSetCmd()  // (14063C960)
{
	ddlState_t classSetsState;
	if (MoveToClassSets(&classSetsState, "customMatchClassSets"))
		BG_UnlockablesCopyToClassSetCmdInternal(CONTROLLER_INDEX_0, LiveStats_GetCACRoot(CONTROLLER_INDEX_0), classSetsState);
}
void BG_UnlockablesCopyToLeagueMatchClassSetCmd()  // (14063CB30)
{
	ddlState_t classSetsState;
	if (MoveToClassSets(&classSetsState, "leagueMatchClassSets"))
		BG_UnlockablesCopyToClassSetCmdInternal(CONTROLLER_INDEX_0, LiveStats_GetCACRoot(CONTROLLER_INDEX_0), classSetsState);
}
void BG_UnlockablesSetPublicMatchClassSetNameFromLocStringCmd()  // (14063CE90)
{
	ddlState_t classSetsState;
	if (MoveToClassSets(&classSetsState, "publicMatchClassSets"))
		BG_UnlockablesSetClassSetNameFromLocStringCmdInternal(CONTROLLER_INDEX_0, &classSetsState);
}
void BG_UnlockablesSetCustomMatchClassSetNameFromLocStringCmd()  // (14063CF10)
{
	ddlState_t classSetsState;
	if (MoveToClassSets(&classSetsState, "customMatchClassSets"))
		BG_UnlockablesSetClassSetNameFromLocStringCmdInternal(CONTROLLER_INDEX_0, &classSetsState);
}
void BG_UnlockablesSetLeagueMatchClassSetNameFromLocStringCmd()  // (14063CF90)
{
	ddlState_t classSetsState;
	if (MoveToClassSets(&classSetsState, "leagueMatchClassSets"))
		BG_UnlockablesSetClassSetNameFromLocStringCmdInternal(CONTROLLER_INDEX_0, &classSetsState);
}

// 00957F90  bgame/bg_unlockable_items_mp.cpp:5187 (14063D3A0): the item a default class has in a slot
int BG_UnlockablesGetDefaultClassSlotIndexFromName(const char *className, const char *slotName)
{
	const int classIndex = BG_UnlockablesGetClassIndexFromName(className);
	const int loadoutSlot = BG_UnlockablesGetLoadoutSlotFromString(slotName);
	if (classIndex == -1 || loadoutSlot == -1)
		return 0;
	const int itemIndex = s_unlockableItems.defaultClassLoadouts[classIndex][loadoutSlot];
	return itemIndex == -1 ? BG_UnlockablesGetDefaultItem(loadoutSlot) : itemIndex;
}

// 0095A2C0  bgame/bg_unlockable_items_mp.cpp:5212 (14063D4A0)
void BG_UnlockablesClearItemNewCmd()
{
	if (Cmd_Argc() < 2)
		return;
	const int itemIndex = BG_UnlockablesGetItemIndexFromName(Cmd_Argv(1));
	if (itemIndex != -1)
		BG_UnlockablesClearItemNew(CONTROLLER_INDEX_0, itemIndex);
}

// 0095A330  bgame/bg_unlockable_items_mp.cpp:5244 (14063D510)
int BG_UnlockablesGetNumPurchasedItemsInCurrentList(ControllerIndex_t controllerIndex)
{
	int count = 0;
	for (int i = 0; i < s_unlockableItems.numItemsInSlot; ++i)
	{
		const itemInfo_t *itemInfo = s_unlockableItems.itemsInSlot[i];
		if (itemInfo && itemInfo->isValid && BG_UnlockablesIsItemPurchased(controllerIndex, itemInfo->index))
			++count;
	}
	return count;
}

// The end of the next two. Both look at 257 items, as the server's do: one more than there are, which is the start of
// defaultClassLoadouts read as an item.
static int SortItemList()
{
	qsort(s_unlockableItems.itemsInSlot, s_unlockableItems.numItemsInSlot, sizeof(s_unlockableItems.itemsInSlot[0]),
	      BG_UnlockablesCompareItemsBySortKey);
	return s_unlockableItems.numItemsInSlot;
}

// 009580A0  bgame/bg_unlockable_items_mp.cpp:5317 (14063D6E0): the items of a group that can be bought
int BG_UnlockablesBuildItemListForGroup(itemGroup_t group)
{
	s_unlockableItems.numItemsInSlot = 0;
	itemInfo_t *itemInfo = s_unlockableItems.itemTable;
	for (int i = 0; group != ITEMGROUP_COUNT && i <= MAX_UNLOCKABLE_ITEMS; ++i, ++itemInfo)
	{
		if (itemInfo->isValid && itemInfo->group == group && itemInfo->cost >= 0)
			s_unlockableItems.itemsInSlot[s_unlockableItems.numItemsInSlot++] = itemInfo;
	}
	return SortItemList();
}

// 00958150  bgame/bg_unlockable_items_mp.cpp:5355 (14063D7C0): all the items of a group
int BG_UnlockablesBuildItemListForGroupForWeaponTable(itemGroup_t group)
{
	s_unlockableItems.numItemsInSlot = 0;
	itemInfo_t *itemInfo = s_unlockableItems.itemTable;
	for (int i = 0; group != ITEMGROUP_COUNT && i <= MAX_UNLOCKABLE_ITEMS; ++i, ++itemInfo)
	{
		if (itemInfo->isValid && itemInfo->group == group)
			s_unlockableItems.itemsInSlot[s_unlockableItems.numItemsInSlot++] = itemInfo;
	}
	return SortItemList();
}
#endif
