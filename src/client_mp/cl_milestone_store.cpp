// client_mp/cl_milestone.cpp (CoDMPServer_PC: cl_milestone.obj), the Store build's functions: the challenges' table.
// Its rows are sorted by the hash of the stat's name within each group of a type.
#ifdef T6_STORE
#define T6_SOURCE "client_mp/cl_milestone.cpp"

#include <string.h>

#include "bgame/bg_unlockables_store.h"
#include "bgame/bg_weapons_attachment_store.h"
#include "qcommon/qcommon.h"
#include "t6_static.h"
#include "universal/com_stringtable_store.h"
#include "universal/q_parse_store.h"

extern "C" int tolower(int c);

enum statsMilestoneTypes_t
{
	MILESTONE_GLOBAL = 0,
	MILESTONE_WEAPON = 1,
	MILESTONE_GAMEMODE = 2,
	MILESTONE_GROUP = 3,
	MILESTONE_ATTACHMENTS = 4,
	MILESTONE_INVALID = 5,
};

enum milestoneTableColumns_t
{
	MILESTONE_COLUMN_EXCLUDE = 8,
	MILESTONE_COLUMN_INCLUDE = 13,
};

// universal/com_stringtable.cpp: the tables found by number and their names (the challenges' are 1 to 4)
extern const char *s_coreAssetNames[];
extern const StringTable *s_coreAssets[];

int BG_UnlockablesGetItemIndexFromRef(const char *itemName);
int LiveStats_GetGameTypeIndexFromRef(const char *gameTypeRef);

// qcommon/bitarray.h (inlined)
static inline bool Com_BitCheck(const unsigned int *array, int bit)
{
	return (array[bit >> 5] >> (bit & 0x1F)) & 1;
}

// 0050A200  client_mp/cl_milestone.cpp:153 (1401B6FD0)
statsMilestoneTypes_t CL_GetChallengeType(const char *statsType)
{
	if (!statsType)
		return MILESTONE_INVALID;
	if (!strcmp(statsType, "global"))
		return MILESTONE_GLOBAL;
	if (!strcmp(statsType, "group"))
		return MILESTONE_GROUP;
	if (!strcmp(statsType, "attachment"))
		return MILESTONE_ATTACHMENTS;
	return strcmp(statsType, "gamemode") ? MILESTONE_WEAPON : MILESTONE_GAMEMODE;
}

// 0050A6B0  client_mp/cl_milestone.cpp:453 (1401B7670)
// The first row of a stat among numEntries rows from startEntry on, or null. The search's upper end is one row past the
// last, so the row after them can be the answer too.
challengeTableRow_t *FindFirstChallengeRowBSearch(int startEntry, int numEntries, int statNameHash)
{
	challengeTableRow_t *rows = s_challengeTableInfo.challengeTable;
	const int end = startEntry + numEntries;
	int low = startEntry;
	int high = end;
	while (low <= high)
	{
		const int middle = (high + low) / 2;
		const int hash = rows[middle].statNameHash;
		if (statNameHash > hash)
			low = middle + 1;
		else if (statNameHash < hash)
			high = middle - 1;
		else if (middle > startEntry && rows[middle - 1].statNameHash == hash)
			high = middle - 1;
		else if (middle + 1 == end || rows[middle + 1].statNameHash != hash || middle == startEntry ||
			rows[middle - 1].statNameHash != hash)
			return &rows[middle];
	}
	return nullptr;
}

// 0050A760  client_mp/cl_milestone.cpp:492 (1401B7730)
// The first challenge of a stat that counts for an item (-1: whatever the item).
challengeTableRow_t *CL_FindFirstChallengeRow(int challengeType, int statNameHash, int itemIndex)
{
	challengeTableRow_t *row =
		FindFirstChallengeRowBSearch(s_challengeTableInfo.startIndices[challengeType][0],
			(unsigned short)s_challengeTableInfo.numEntries[challengeType][0], statNameHash);
	if (!row || itemIndex == -1)
		return row;
	for (; row->index && row->type == challengeType && row->statNameHash == statNameHash; ++row)
	{
		if (!Com_BitCheck(row->excludeItemsMask, itemIndex))
			return row;
	}
	return nullptr;
}

// 0050A7E0  client_mp/cl_milestone.cpp:514 (1401B77C0)
// The first challenge of a weapon's stat, among those of its group. An itemIndex that isn't an item gives group -1, and
// so the last group's rows of the type before.
challengeTableRow_t *CL_FindFirstWeaponChallengeRow(int challengeType, int statNameHash, int itemIndex)
{
	// BG_UnlockablesGetItemGroupEnum, inlined
	int group = -1;
	if (itemIndex < MAX_UNLOCKABLE_ITEMS && itemIndex != -1 && s_unlockableItems.itemTable[itemIndex].isValid)
		group = s_unlockableItems.itemTable[itemIndex].group;
	challengeTableRow_t *row =
		FindFirstChallengeRowBSearch((&s_challengeTableInfo.startIndices[challengeType][0])[group],
			(unsigned short)(&s_challengeTableInfo.numEntries[challengeType][0])[group], statNameHash);
	if (!row)
		return nullptr;
	for (; row->group == group && row->type == challengeType && row->statNameHash == statNameHash; ++row)
	{
		if (!Com_BitCheck(row->excludeItemsMask, itemIndex))
			return row;
	}
	return nullptr;
}

// 0050A940  client_mp/cl_milestone.cpp:583 (1401B78A0; the server's calls FindNextCompletedChallenge)
// From a challenge's row on, the first tier the new value reaches and the old one didn't, which the player's prestige and
// rank have unlocked and which counts for the item (-1: whatever the item).
challengeTableRow_t *CL_GetNextCompletedChallenge(int oldValue, int currentValue, int rank, int prestige,
	challengeTableRow_t *challengeRow, int itemIndex)
{
	if (!challengeRow || challengeRow->maxVal > (unsigned int)currentValue)
		return nullptr;
	const int statNameHash = challengeRow->statNameHash;
	const signed char type = challengeRow->type;
	const signed char group = challengeRow->group;
	do
	{
		if (challengeRow->type != type || challengeRow->group != group)
			return nullptr;
		const int unlockPLevel = challengeRow->unlockPLevel;
		if ((prestige > unlockPLevel || (prestige == unlockPLevel && rank >= challengeRow->unlockLevel)) &&
			(itemIndex == -1 || !Com_BitCheck(challengeRow->excludeItemsMask, itemIndex)) &&
			challengeRow->maxVal > (unsigned int)oldValue && challengeRow->maxVal <= (unsigned int)currentValue)
			return challengeRow;
		++challengeRow;
	} while (challengeRow->statNameHash == statNameHash);
	return nullptr;
}

// 0050AB50  client_mp/cl_milestone.cpp:966 (1401B7FD0): a cell of the row's line in its file
const char *CL_GetChallengeRowData(challengeTableRow_t *challengeRow, milestoneTableColumns_t column)
{
	if (!challengeRow)
		return nullptr;
	const int file = challengeRow->tableNumber + 1;
	if (!s_coreAssets[file])
		StringTable_GetAsset(s_coreAssetNames[file], &s_coreAssets[file]);
	const StringTable *table = s_coreAssets[file];
	if (!table)
		return nullptr;
	return StringTable_GetColumnValueForRow(table, challengeRow->row, column);
}

// 0050AD60  client_mp/cl_milestone.cpp:1045 (1401B8090, with the server's CL_GetChallengeStatNameByName inlined)
// The stat a game type's challenge counts: the name itself when it is a stat's, else the stat with that text for the
// game type.
const char *CL_GetGameTypeChallengeStatNameByName(const char *statName, int gameTypeIndex)
{
	const challengeHashLookup_t &lookup = s_challengeTableInfo.gametypeChallengeHashLookup;
	int hash = statName ? 0x1505 : 0;  // Com_HashString, inlined
	for (const char *c = statName; c && *c; ++c)
		hash = 33 * hash + tolower(*c);
	for (int i = 0; i < lookup.baseStatNameCount; ++i)
	{
		if (lookup.baseStatNameHash[i] == hash)
			return statName;
	}
	if (gameTypeIndex == -1 || !statName || !*statName)
		return nullptr;
	for (int i = 0; i < lookup.challengeStatCount; ++i)
	{
		if (s_challengeTableInfo.gametypeHashNames[lookup.challengeStatCount * gameTypeIndex + i].hash == hash)
			return lookup.challengeStatNames[i];
	}
	return nullptr;
}

// client_mp/cl_milestone.cpp (inlined): the bit of an item, game type, item group or attachment, by the row's type
static inline int ParseItemIndex(const challengeTableRow_t *challengeRow, const char *token)
{
	switch (challengeRow->type)
	{
	case MILESTONE_GLOBAL:
	case MILESTONE_WEAPON:
		return BG_UnlockablesGetItemIndexFromRef(token);
	case MILESTONE_GAMEMODE:
		return LiveStats_GetGameTypeIndexFromRef(token);
	case MILESTONE_GROUP:
		return BG_UnlockablesGetItemGroupFromName(token);
	case MILESTONE_ATTACHMENTS:
		return BG_GetAttachmentIndex(token);
	}
	return -1;
}

// universal/q_parse.cpp (inlined)
static void Com_EndParseSession()
{
	ParseThreadInfo *parse = Com_GetParseThreadInfo();
	if (!parse->parseInfoNum)
		Com_Error(ERR_FATAL, "\x15" "Com_EndParseSession: session underflow");
	--parse->parseInfoNum;
}

// 0050AE50  client_mp/cl_milestone.cpp:273 (1401B7080)
// What a challenge counts for: everything but the listed, or only the listed. A row with both lists or neither is left
// as it was.
void ParseChallengeExceptions(challengeTableRow_t *challengeRow)
{
	if (!challengeRow)
		return;
	const char *exceptions = CL_GetChallengeRowData(challengeRow, MILESTONE_COLUMN_EXCLUDE);
	const char *inclusions = CL_GetChallengeRowData(challengeRow, MILESTONE_COLUMN_INCLUDE);
	if (!exceptions || !inclusions || !*exceptions == !*inclusions)
		return;
	const bool exclude = *exceptions != 0;
	const char *parseLocation = exclude ? exceptions : inclusions;
	memset(challengeRow->excludeItemsMask, exclude ? 0 : 0xFF, sizeof(challengeRow->excludeItemsMask));
	Com_BeginParseSession("items");
	{
		ParseThreadInfo *parse = Com_GetParseThreadInfo();  // Com_SetSpaceDelimited, inlined
		parse->parseInfo[parse->parseInfoNum].spaceDelimited = false;
	}
	for (;;)
	{
		const char *token = Com_ParseOnLine(&parseLocation);
		if (!parseLocation || !token)
			break;
		const int bit = ParseItemIndex(challengeRow, token);
		if (bit == -1)
			continue;
		if (exclude)
			challengeRow->excludeItemsMask[bit >> 5] |= 1u << (bit & 0x1F);
		else
			challengeRow->excludeItemsMask[bit >> 5] &= ~(1u << (bit & 0x1F));
	}
	Com_EndParseSession();
}

itemGroup_t BG_UnlockablesGetItemGroupEnum(int itemIndex);

// 0050A9B0  client_mp/cl_milestone.cpp:781 (1401B7D00): the first challenge whose reward is this option of this weapon
// (not excluded for it)
challengeTableRow_t *CL_FindChallegeRowForWeaponOption(int itemIndex, int unlockItem)
{
	int group = -1;
	for (unsigned int i = 0; i < s_challengeTableInfo.challengeCount; ++i)
	{
		challengeTableRow_t *row = &s_challengeTableInfo.challengeTable[i];
		if (row->unlockItem != unlockItem)
			continue;
		if (row->type == MILESTONE_WEAPON || row->type == MILESTONE_GROUP)
			group = BG_UnlockablesGetItemGroupEnum(itemIndex);
		const bool ofGroup = row->type == MILESTONE_WEAPON && row->group == group;
		if ((ofGroup || row->type == MILESTONE_GLOBAL || row->type == MILESTONE_ATTACHMENTS) &&
			!Com_BitCheck(row->excludeItemsMask, itemIndex))
			return row;
		if (row->type == MILESTONE_GROUP && !Com_BitCheck(row->excludeItemsMask, group))
			return row;
	}
	return nullptr;
}
#endif
