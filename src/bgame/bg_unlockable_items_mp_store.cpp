// bgame/bg_unlockable_items_mp.cpp (Store builds): what the player's rank, prestige, challenges, weapon levels and
// tokens unlock, and the console commands of the class menus.
#ifdef T6_STORE

#include <stdlib.h>

#include "bgame/bg_unlockables_store.h"
#include "live/live_stats_store.h"

// the path in the Store's own build
#define BG_UNLOCKABLE_ITEMS_MP_CPP \
	"d:\\workspace\\outrun\\t6\\pc\\dev\\code\\src\\bgame\\bg_unlockable_items_mp.cpp"

int Cmd_Argc();
const char *Cmd_Argv(int argIndex);

// client_mp/cl_milestone.cpp: the stat a challenge counts for one weapon, group, attachment or game type
const char *CL_GetChallengeStatName(challengeTableRow_t *challengeRow, int index);

extern "C" unsigned int store_143ED8224;  // qcommon/com_gamemodes.cpp's sGameModeState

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

static bool Com_GameMode_IsMode(int mode) { return (store_143ED8224 & (1u << mode)) != 0; }

enum
{
	GAMEMODE_LOCAL_SPLITSCREEN = 2,
	GAMEMODE_THEATER = 5,
	GAMEMODE_LEAGUE_MATCH = 6,
};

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
#endif
