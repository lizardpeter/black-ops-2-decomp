// bgame/bg_unlockable_items.cpp, bg_unlockable_items_mp.cpp, bg_emblems.cpp: what the player has unlocked, bought and
// equipped (Store builds). Layouts from the server PDB at the x64 offsets the Store uses.
#pragma once
#ifdef T6_STORE

#include "ddl/ddl_state.h"
#include "qcommon/qcommon.h"
#include "universal/q_shared.h"

enum loadoutClass_t
{
	CLASS_INVALID = -1,
	CUSTOM_CLASS_1 = 0,
	CUSTOM_CLASS_COUNT = 10,
	DEFAULT_CLASS_FIRST = 10,
	TOTAL_CLASS_COUNT = 15,
};

enum loadoutSlot_t
{
	LOADOUTSLOT_INVALID = -1,
	LOADOUTSLOT_PRIMARY_WEAPON = 0,
	LOADOUTSLOT_SECONDARY_WEAPON = 10,
	LOADOUTSLOT_PRIMARY_GRENADE = 27,
	LOADOUTSLOT_SPECIAL_GRENADE = 32,
	LOADOUTSLOT_GLOBAL_FIRST = 40,  // name made up: four slots every class shares
	LOADOUTSLOT_GLOBAL_COUNT = 4,
	LOADOUTSLOT_COUNT = 44,
};

enum itemGroup_t
{
	ITEMGROUP_INVALID = -1,
	ITEMGROUP_COUNT = 20,
};

enum prestigeTokenType_e
{
	PRESTIGE_TOKEN_RESPEC = 0,
	PRESTIGE_TOKEN_RESET_STATS = 1,
	PRESTIGE_TOKEN_EXTRA_CAC = 2,
	PRESTIGE_TOKEN_COUNT = 3,
};

struct gunLevelRow_t
{
	unsigned short targetXP;
	unsigned short rewardXP;
	unsigned char attachment;
	unsigned char rankID;
	unsigned char itemIndex;
};
static_assert(sizeof(gunLevelRow_t) == 8, "gunLevelRow_t");
static_assert(__builtin_offsetof(gunLevelRow_t, itemIndex) == 6, "gunLevelRow_t.itemIndex");

struct itemInfo_t
{
	short index;
	short dwIndex;
	short dwBaseIndex;
	short row;
	signed char unlockLevel;
	signed char unlockPLevel;  // below 0: any prestige will do
	signed char cost;
	unsigned char isNullItem : 1;
	unsigned char isPassive : 1;
	unsigned char isValid : 1;
	unsigned char count : 2;
	signed char dwCost;
	signed char allocationCost;
	unsigned char dlcIndex;
	unsigned char sortKey;
	short momentumCost;
	loadoutSlot_t loadoutSlot;
	itemGroup_t group;
	gunLevelRow_t *firstGunLevelRow;  // the item's rows are consecutive
	int nameHash;
	int refHash;
	int defaultClassBits;
	unsigned char numAttachments[6];
	signed char attachments[30];
	unsigned short gunLevelIndex[30];
};
static_assert(sizeof(itemInfo_t) == 0x98, "itemInfo_t");
static_assert(__builtin_offsetof(itemInfo_t, sortKey) == 0xF, "itemInfo_t.sortKey");
static_assert(__builtin_offsetof(itemInfo_t, loadoutSlot) == 0x14, "itemInfo_t.loadoutSlot");
static_assert(__builtin_offsetof(itemInfo_t, allocationCost) == 0xD, "itemInfo_t.allocationCost");
static_assert(__builtin_offsetof(itemInfo_t, group) == 0x18, "itemInfo_t.group");
static_assert(__builtin_offsetof(itemInfo_t, firstGunLevelRow) == 0x20, "itemInfo_t.firstGunLevelRow");

enum { MAX_UNLOCKABLE_ITEMS = 256 };

struct unlockableItemsData
{
	int maxItem;
	int numItems;
	itemInfo_t itemTable[MAX_UNLOCKABLE_ITEMS];
	short defaultClassLoadouts[15][LOADOUTSLOT_COUNT];
	itemInfo_t *itemsInSlot[MAX_UNLOCKABLE_ITEMS];
	int numItemsInSlot;
	int numPurchasedItemsInSlot;
	short defaultItems[LOADOUTSLOT_COUNT];
	short actualDefaultItems[LOADOUTSLOT_COUNT];
	int clanTagFeatureRows[256];
	int numClanTagFeatures;
	gunLevelRow_t gunLevelRows[1024];
	short numGunLevelRows;
	// specialtyCollection, numSpecialtyCollection: not read here
};
static_assert(__builtin_offsetof(unlockableItemsData, gunLevelRows) == 0xA9EC, "unlockableItemsData.gunLevelRows");
static_assert(__builtin_offsetof(unlockableItemsData, itemsInSlot) == 0x9D30, "unlockableItemsData.itemsInSlot");
static_assert(__builtin_offsetof(unlockableItemsData, numItemsInSlot) == 0xA530, "unlockableItemsData.numItemsInSlot");
static_assert(__builtin_offsetof(unlockableItemsData, defaultItems) == 0xA538, "unlockableItemsData.defaultItems");

struct unlockMapping_t
{
	const char *name;
	const char *stringRef;
};
static_assert(sizeof(unlockMapping_t) == 0x10, "unlockMapping_t");

struct unlockableItemsDataShared
{
	unlockMapping_t unlockMappings[20];
	int itemGroupToUnlock[ITEMGROUP_COUNT];
	int itemGroupCount[ITEMGROUP_COUNT];
};
static_assert(sizeof(unlockableItemsDataShared) == 0x1E0, "unlockableItemsDataShared");

struct CACRoot
{
	unsigned char *buffer;
	ddlState_t *rootState;
};

struct challengeTableRow_t
{
	const char *challengeStatName;
	int statNameHash;
	unsigned int maxVal;
	unsigned short index;
	unsigned short row;
	unsigned short rewardXP;
	unsigned char unlockLevel;
	unsigned char unlockItem;
	unsigned char unlockPLevel : 4;
	unsigned char tableNumber : 3;
	signed char type;  // whose stat it counts: see BG_UnlockablesGetStatPathForChallenge
	const char *unlockImageName;
	int unlockImageHash;
	unsigned int xPGroupMask;
	unsigned short prerequisite;
	signed char group;
	unsigned char isLifeTime : 1;
	unsigned char isMastery : 1;
	unsigned char isMaxLevel : 1;
	unsigned char isItemUnlocked : 1;
	unsigned char isExpert : 1;
	unsigned char resetOnPrestige : 1;
	unsigned char setGlobalStat : 1;
	unsigned int excludeItemsMask[8];
};
static_assert(sizeof(challengeTableRow_t) == 0x58, "challengeTableRow_t");
static_assert(__builtin_offsetof(challengeTableRow_t, type) == 0x19, "challengeTableRow_t.type");
static_assert(__builtin_offsetof(challengeTableRow_t, group) == 0x32, "challengeTableRow_t.group");

enum { MAX_CHALLENGES = 1024 };

struct hashName_t
{
	int hash;
	const char *name;
};

struct challengeHashLookup_t
{
	const char **baseStatNames;
	int baseStatNameCount;
	int *baseStatNameHash;
	const char **challengeStatNames;
	int challengeStatCount;
};

struct challengeTableInfo_t
{
	challengeTableRow_t challengeTable[MAX_CHALLENGES];
	short startIndices[5][20];
	short numEntries[5][20];
	short challengeRowIndices[MAX_CHALLENGES];  // a challenge's row by its index, -1 for none
	short uniqueChallengeIndices[MAX_CHALLENGES];
	unsigned int challengeCount;
	unsigned int uniqueChallengeCount;
	hashName_t itemHashNames[1536];
	hashName_t attachmentHashNames[180];
	hashName_t groupHashNames[120];
	hashName_t gametypeHashNames[640];
	int weaponStatHash[11];
	int gametypeStatHash[18];
	challengeHashLookup_t weaponChallengeHashLookup;
	challengeHashLookup_t gametypeChallengeHashLookup;
};
static_assert(__builtin_offsetof(challengeTableInfo_t, startIndices) == 0x16000, "challengeTableInfo_t");
static_assert(__builtin_offsetof(challengeTableInfo_t, gametypeHashNames) == 0x1E458, "challengeTableInfo_t");  // 1401B8090
static_assert(__builtin_offsetof(challengeTableInfo_t, gametypeChallengeHashLookup) == 0x20CF8, "challengeTableInfo_t");  // 1401B8090
static_assert(__builtin_offsetof(challengeTableInfo_t, challengeRowIndices) == 0x16190, "challengeTableInfo_t");

struct emblemChallengeLookup_t
{
	short challengeIndex;
	unsigned char itemIndex;
};
static_assert(sizeof(emblemChallengeLookup_t) == 4, "emblemChallengeLookup_t");

struct EmblemChallengeTable
{
	emblemChallengeLookup_t emblemChallengeLookups[1024];
	emblemChallengeLookup_t backingChallengeLookups[580];  // one per EmblemSet background; the server has 512
};
static_assert(__builtin_offsetof(EmblemChallengeTable, backingChallengeLookups) == 0x1000, "EmblemChallengeTable");

struct EmblemIcon
{
	void *image;  // GfxImage
	const char *description;
	float outlineSize;
	int cost;
	int unlockLevel;
	int unlockPLevel;
	int unclassifyAt;  // how many icons the player must own to see it
	int sortKey;
	unsigned short iconType;
	unsigned short category;
};
static_assert(sizeof(EmblemIcon) == 0x30, "EmblemIcon");

struct EmblemBackground
{
	void *material;  // Material
	const char *description;
	int cost;
	int unlockLevel;
	int unlockPLevel;
	int unclassifyAt;
	int sortKey;
	unsigned short bgCategory;
	int mtxIndex;  // -1, or the micro-transaction item it comes with
};
static_assert(sizeof(EmblemBackground) == 0x30, "EmblemBackground");
static_assert(__builtin_offsetof(EmblemBackground, mtxIndex) == 0x28, "EmblemBackground.mtxIndex");

// The runtime set, with fixed arrays (the zone asset of the same name has pointers).
struct EmblemSet
{
	unsigned char unknown0[0x188];
	int categoryCount;
	unsigned char unknown18C[0x4A0 - 0x18C];
	int iconCount;
	EmblemIcon icons[1024];
	int backgroundCount;
	EmblemBackground backgrounds[580];
	int backgroundLookupCount;
	short backgroundLookup[580];  // its length isn't known: the most there are backgrounds
};
static_assert(__builtin_offsetof(EmblemSet, categoryCount) == 0x188, "EmblemSet.categoryCount");
static_assert(__builtin_offsetof(EmblemSet, icons) == 0x4A8, "EmblemSet.icons");
static_assert(__builtin_offsetof(EmblemSet, backgroundCount) == 0xC4A8, "EmblemSet.backgroundCount");
static_assert(__builtin_offsetof(EmblemSet, backgrounds) == 0xC4B0, "EmblemSet.backgrounds");
static_assert(__builtin_offsetof(EmblemSet, backgroundLookupCount) == 0x13170, "EmblemSet.backgroundLookupCount");
static_assert(__builtin_offsetof(EmblemSet, backgroundLookup) == 0x13174, "EmblemSet.backgroundLookup");

struct ResultCache
{
	ControllerIndex_t controllerIndex;
	unsigned int flush;
	unsigned int use;
	unsigned short include;
	unsigned short exclude;
	int count;
	short ids[1024];
};
static_assert(sizeof(ResultCache) == 0x814, "ResultCache");

struct PurchasedCount  // name made up: the element type of s_backgroundPurchasedCount
{
	unsigned int flush;  // s_flushCount when it was counted
	int count;
};

extern "C" unlockableItemsData s_unlockableItems;
extern unlockableItemsDataShared s_unlockableItemsShared;
extern challengeTableInfo_t s_challengeTableInfo;
extern EmblemChallengeTable s_emblemChallengeTable;
extern EmblemSet *s_emblemSet;
extern const char *s_itemGroupNames[ITEMGROUP_COUNT];
extern const char *s_loadoutNames[LOADOUTSLOT_COUNT];
extern const char *s_defaultClassNames[TOTAL_CLASS_COUNT];

// bg_unlockable_items.cpp
int BG_UnlockablesGetCurrentUnlocks(ControllerIndex_t controllerIndex, int unlockIndex);
int BG_UnlockablesGetLoadoutItem(const CACRoot &cacRoot, int customClass, int loadoutSlot);
void BG_UnlockablesSetLoadoutItem(const CACRoot &cacRoot, int customClass, int loadoutSlot, int itemIndex);
void BG_UnlockablesEquipClassToSlot(const CACRoot &cacRoot, loadoutClass_t customClass, int itemIndex,
                                    const char *loadoutName);
const CACRoot BG_UnlockablesGetLocalCACRoot(ControllerIndex_t controllerIndex, loadoutClass_t customClass);

// bg_unlockable_items_mp.cpp
int BG_UnlockablesGetItemIndexFromName(const char *itemName);
int BG_UnlockablesGetItemIndexFromRef(const char *itemRef);
const char *BG_UnlockablesGetColStringForItemIndex(int itemIndex, int column);
bool BG_UnlockablesIsItemPurchased(ControllerIndex_t controllerIndex, int itemIndex);
itemGroup_t BG_UnlockablesGetItemGroupFromName(const char *groupName);
bool BG_UnlockablesIsItemDLCAvailable(ControllerIndex_t controllerIndex, int itemIndex);
bool BG_UnlockablesIsItemPermanentlyUnlockedFromBuffer(unsigned char *buffer, int itemIndex);
bool BG_UnlockablesIsItemPublicPurchasedFromBuffer(unsigned char *buffer, int itemIndex);
bool BG_UnlockablesIsPrestigeTokenSpent(unsigned char *buffer, int pLevel);
bool BG_UnlockablesIsItemAttachmentLockedFromBuffer(unsigned char *statsBuffer, int itemIndex, int attachmentNum);
bool BG_UnlockablesItemOptionLockedByChallenge(ControllerIndex_t controllerIndex, int itemIndex, int optionIndex);
bool ChallengeLockedByXPGroup(ControllerIndex_t controllerIndex, challengeTableRow_t *challengeRow);
void BG_UnlockablesEquipClassSpecialPropertiesToSlot(const CACRoot &cacRoot, loadoutClass_t customClass, int itemIndex,
                                                     const char *loadoutName);
int BG_UnlockablesBuildItemListForGroup(itemGroup_t group);
int BG_UnlockablesBuildItemListForGroupForWeaponTable(itemGroup_t group);
int BG_UnlockablesGetNumPurchasedItemsInCurrentList(ControllerIndex_t controllerIndex);
int BG_UnlockablesCompareItemsBySortKey(const void *a, const void *b);
int BG_UnlockablesGetGunXPFromBuffer(unsigned char *statsBuffer, int itemIndex);
int BG_UnlockablesGetGunPLevelFromBuffer(unsigned char *statsBuffer, int itemIndex);
bool BG_UnlockablesIsMaxLevelFromBuffer(unsigned char *statsBuffer, int itemIndex);
bool BG_UnlockablesSpendPrestigeToken(unsigned char *buffer, prestigeTokenType_e tokenType);
bool BG_UnlockablesIsItemLockedFromBuffer(unsigned char *buffer, int itemIndex);
bool BG_UnlockablesIsItemLocked(ControllerIndex_t controllerIndex, int itemIndex);
bool BG_UnlockablesIsItemNew(ControllerIndex_t controllerIndex, int itemIndex);
bool BG_UnlockablesSetItemPurchased(ControllerIndex_t controllerIndex, int itemIndex, bool isPurchased);
bool BG_UnlockablesIsItemAttachmentLocked(ControllerIndex_t controllerIndex, int itemIndex, int attachmentNum);
extern "C" int BG_UnlockablesGetStatPathForChallenge(ddlState_t *resultState, challengeTableRow_t *challengeRow,
                                                     int index);
bool BG_UnlockablesItemOptionLocked(ControllerIndex_t controllerIndex, int itemIndex, int optionIndex);
bool BG_UnlockablesEmblemOrBackingLockedByChallenge(ControllerIndex_t controllerIndex,
                                                    emblemChallengeLookup_t *challengeLookup, bool otherPlayer);
bool BG_UnlockablesEmblemLockedByChallenge(ControllerIndex_t controllerIndex, int emblemIndex);
bool BG_UnlockablesEmblemBackingLockedByChallenge(ControllerIndex_t controllerIndex, int backingIndex, bool otherPlayer);
void BG_UnlockablesClearItemNew(ControllerIndex_t controllerIndex, int itemIndex);
void BG_UnlockablesEquipDefaultItemToSlotCmd();
void BG_UnlockablesBuildItemListForGroupForWeaponTableCmd();
void BG_UnlockablesBuildItemListForGroupNameCmd();
void BG_UnlockablesCopyClassCmd();

// bg_emblems.cpp
int BG_EmblemsGetPurchasedLayerCount(ControllerIndex_t controllerIndex);
const char *BG_EmblemsGetIconDesc(ControllerIndex_t controllerIndex, short id);
ResultCache *BG_EmblemsGetResults(ControllerIndex_t controllerIndex, unsigned short include, unsigned short exclude);
bool BG_EmblemsIsIconLocked(ControllerIndex_t controllerIndex, short id);
bool BG_EmblemsIsIconPurchased(ControllerIndex_t controllerIndex, short id);
void BG_EmblemsCheckEmblemAndBackingUnlocks(ControllerIndex_t controllerIndex);
int BG_EmblemsGetPurchasedBackgroundCount(ControllerIndex_t controllerIndex);
bool BG_EmblemsIsBackgroundClassified(ControllerIndex_t controllerIndex, short id);
bool BG_EmblemsIsBackgroundPurchased(ControllerIndex_t controllerIndex, short id);

// bg_unlockable_items_mp.cpp's FindEntryInList (inlined): a name's place in a list that may have gaps, -1 for none
static inline int FindEntryInList(const char *name, const char *const *list, int count)
{
	for (int i = 0; i < count; ++i)
	{
		if (list[i] && !I_stricmp(name, list[i]))
			return i;
	}
	return -1;
}

// 00955FC0  bg_unlockable_items_mp.cpp:2056 (inlined)
static inline int BG_UnlockablesGetLoadoutSlotFromString(const char *slotName)
{
	if (!slotName || !*slotName)
		return -1;
	return FindEntryInList(slotName, s_loadoutNames, LOADOUTSLOT_COUNT);
}
#endif
