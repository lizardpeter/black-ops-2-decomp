// enhanced/live/live_unlock_all.cpp: the `unlockall` console command (P0134; Store MP).
//
// Nothing in the game is unlocked by a flag: each lock compares the player's stats (ddl_mp/stats.ddl) with a table.
//
// - Items (weapons, perks, scorestreaks): the rank of the player's XP and the prestige, then `purchased`
//   (BG_UnlockablesIsItemLockedFromBuffer 140637E40, BG_UnlockablesIsItemPublicPurchasedFromBuffer 140639250).
// - Attachments and a weapon's top level: the weapon's own xp and plevel (BG_UnlockablesIsMaxLevelFromBuffer 140636550).
// - Camos, reticles, emblems and calling cards: a challenge's counter against the challenge's maxVal
//   (BG_UnlockablesItemOptionLockedByChallenge 14063A1D0, BG_UnlockablesEmblemOrBackingLockedByChallenge 14063A5A0).
// - Create a Class sets 6 to 10: one for each spent prestige token of type prestige_extra_cac, tokens 1 to the
//   prestige level (BG_UnlockablesGetCustomClassCount 140638D20).
//
// So the command writes those stats, up to what the game's own tables ask (rank, gun level and challenge tables as the
// game loaded them), through the game's own DDL calls, and has the game save the profile. It only raises a stat; the
// prestige tokens it spends are the exception. The change is permanent, like playing for it.
#if defined(T6_STORE) && !defined(T6_STORE_ZM)
#include "enhanced/live_unlock_all.h"

#include "qcommon/qcommon.h"
#include "universal/q_shared.h"

// The x64 layouts of the server PDB's ddl and unlock structures (analysis/CoDMPServer_PC/pdb/types.h)
struct ddlMemberDef_t
{
	const char *name;
	int size;  // in bits, the whole array
	int offset;
	int type;
	int externalIndex;
	unsigned rangeLimit;
	unsigned serverDelta;
	unsigned clientDelta;
	int arraySize;
	int enumIndex;
	int permission;
};
static_assert(__builtin_offsetof(ddlMemberDef_t, arraySize) == 0x24, "ddlMemberDef_t");

struct ddlState_t
{
	int absoluteOffset;
	int arrayIndex;
	ddlMemberDef_t *member;
	const void *ddl;
	int returnCode;
};
static_assert(sizeof(ddlState_t) == 0x20, "ddlState_t");

struct challengeTableRow_t
{
	const char *challengeStatName;
	int statNameHash;
	unsigned maxVal;
	unsigned short index;
	unsigned short row;
	unsigned short rewardXP;
	unsigned char unlockLevel;
	unsigned char unlockItem;
	unsigned char unlockPLevelAndTable;
	char type;
	const char *unlockImageName;
	int unlockImageHash;
	unsigned xPGroupMask;
	unsigned short prerequisite;
	char group;
	unsigned char flags;  // isLifeTime, isMastery, isMaxLevel, isItemUnlocked, isExpert, resetOnPrestige, setGlobalStat
	unsigned excludeItemsMask[8];
};
static_assert(__builtin_offsetof(challengeTableRow_t, group) == 0x32 && sizeof(challengeTableRow_t) == 0x58,
              "challengeTableRow_t");

struct gunLevelRow_t
{
	unsigned short targetXP;
	unsigned short rewardXP;
	unsigned char attachment;
	unsigned char rankID;
	unsigned char itemIndex;
};
static_assert(sizeof(gunLevelRow_t) == 8, "gunLevelRow_t");

struct itemInfo_t
{
	short index, dwIndex, dwBaseIndex, row;
	char unlockLevel, unlockPLevel, cost;
	unsigned char flags;  // isNullItem 1, isPassive 2, isValid 4
	char dwCost, allocationCost;
	unsigned char dlcIndex, sortKey;
	short momentumCost;
	int loadoutSlot;
	int group;
	const gunLevelRow_t *firstGunLevelRow;
	int nameHash, refHash, defaultClassBits;
	unsigned char numAttachments[6];
	char attachments[30];
	unsigned short gunLevelIndex[30];
};
static_assert(__builtin_offsetof(itemInfo_t, firstGunLevelRow) == 0x20 && sizeof(itemInfo_t) == 0x98, "itemInfo_t");

// The unlockable items as the Store keeps them: a count, then the items
struct unlockableItems_t
{
	int count;
	itemInfo_t items[256];
};

// The rank table: per rank its lowest and highest XP and its number
struct rankTable_t
{
	int minXP[96];
	int maxXP[96];
	int rank[96];
};

enum statsLocation : int
{
	STATS_LOCATION_NORMAL = 0,
};

extern "C"
{
int DDL_MoveTo(const ddlState_t *from, ddlState_t *to, int depth, ...);
int DDL_SetInt(ddlState_t *state, int value, unsigned char *buffer);
unsigned DDL_Buffer_ReadBits(unsigned char *buffer, int offset, int size);
int BG_UnlockablesGetStatPathForChallenge(ddlState_t *state, const challengeTableRow_t *row, int index);
int CL_GetMaxPrestige();
extern ddlState_t s_playerStatsRootState;
extern challengeTableRow_t s_challengeRows[];
extern int s_challengeRowCount;
extern unlockableItems_t s_unlockableItems;
extern rankTable_t s_rankTable;
extern int s_rankTableLast;
}
extern int LiveStats_CanPerformStatOperation(ControllerIndex_t controllerIndex);
extern bool LiveStorage_VerifyStatsPresent(ControllerIndex_t controllerIndex, statsLocation location,
                                           const char *file, const char *func, int line);
extern void LiveStorage_WritePlayerStats(ControllerIndex_t controllerIndex);
extern unsigned char *LiveStorage_GetStatsBufferWithCaller(ControllerIndex_t controllerIndex, statsLocation location,
                                                           bool create);

namespace
{
constexpr int gametypeCount = 24, attachmentCount = 29, groupCount = 20;  // the enums of ddl_mp/stats.ddl
constexpr int challengeGlobal = 0, challengeWeapon = 1, challengeGametype = 2, challengeGroup = 3,
              challengeAttachment = 4;
constexpr unsigned char itemNull = 1, itemValid = 4;
constexpr int topGunPrestige = 2;  // what BG_UnlockablesIsMaxLevelFromBuffer asks for
constexpr int extraClasses = 5;    // five sets are free, ten the most

unsigned Get(const ddlState_t &state, unsigned char *stats)
{
	return DDL_Buffer_ReadBits(stats, state.absoluteOffset, state.member->size / state.member->arraySize);
}

// Raises the stat at state to value: 1 when it changed
int Raise(ddlState_t &state, unsigned value, unsigned char *stats)
{
	if (!state.member || state.member->arraySize <= 0 || Get(state, stats) >= value)
		return 0;
	return DDL_SetInt(&state, int(value), stats) != 0;
}

int RaiseGlobal(const char *name, int value, unsigned char *stats)
{
	ddlState_t state = {};
	return DDL_MoveTo(&s_playerStatsRootState, &state, 3, "PlayerStatsList", name, "StatValue")
	           ? Raise(state, unsigned(value), stats)
	           : 0;
}

int RaiseItem(int item, const char *field, int value, unsigned char *stats)
{
	char number[12];
	Com_sprintf(number, sizeof(number), "%d", item);
	ddlState_t state = {};
	return DDL_MoveTo(&s_playerStatsRootState, &state, 3, "itemStats", number, field)
	           ? Raise(state, unsigned(value), stats)
	           : 0;
}

const itemInfo_t *Item(int i)
{
	const itemInfo_t &info = s_unlockableItems.items[i];
	return (info.flags & itemValid) && !(info.flags & itemNull) ? &info : nullptr;
}

bool Excluded(const challengeTableRow_t &row, int index) { return row.excludeItemsMask[index >> 5] >> (index & 31) & 1; }

int RaiseChallenge(const challengeTableRow_t &row, int index, unsigned char *stats)
{
	ddlState_t state = {};
	return BG_UnlockablesGetStatPathForChallenge(&state, &row, index) ? Raise(state, row.maxVal, stats) : 0;
}

int RaiseChallenges(unsigned char *stats)
{
	int changed = 0;
	for (int i = 0; i < s_challengeRowCount; ++i)
	{
		const challengeTableRow_t &row = s_challengeRows[i];
		if (!row.maxVal)
			continue;
		switch (row.type)
		{
		case challengeGlobal:
			changed += RaiseChallenge(row, -1, stats);
			break;
		case challengeWeapon:
			for (int item = 0; item < 256; ++item)
				if (const itemInfo_t *info = Item(item))
					if (info->group == row.group && !Excluded(row, item))
						changed += RaiseChallenge(row, item, stats);
			break;
		case challengeGametype:
			for (int g = 0; g < gametypeCount; ++g)
				if (!Excluded(row, g))
					changed += RaiseChallenge(row, g, stats);
			break;
		case challengeGroup:
			for (int g = 0; g < groupCount; ++g)
				if (!Excluded(row, g))
					changed += RaiseChallenge(row, g, stats);
			break;
		case challengeAttachment:
			for (int a = 0; a < attachmentCount; ++a)
				if (!Excluded(row, a))
					changed += RaiseChallenge(row, a, stats);
			break;
		}
	}
	return changed;
}

int RaiseItems(unsigned char *stats)
{
	int changed = 0;
	for (int i = 0; i < 256; ++i)
	{
		const itemInfo_t *info = Item(i);
		if (!info)
			continue;
		changed += RaiseItem(i, "purchased", 1, stats);
		int top = 0;
		for (const gunLevelRow_t *level = info->firstGunLevelRow; level && level->itemIndex == i; ++level)
			top = level->targetXP > top ? level->targetXP : top;
		if (!info->firstGunLevelRow)
			continue;
		changed += RaiseItem(i, "xp", top, stats);
		changed += RaiseItem(i, "pLevel", topGunPrestige, stats);
	}
	return changed;
}

// Spends prestige tokens 1 to 5 on the extra class sets (a token of two types counts for none)
int SpendTokens(unsigned char *stats)
{
	static const char *const types[] = {"PRESTIGE_RESPEC", "PRESTIGE_UNLOCK", "PRESTIGE_RESET_STATS",
	                                    "PRESTIGE_EXTRA_CAC"};
	int changed = 0;
	for (int token = 1; token <= extraClasses; ++token)
	{
		char number[12];
		Com_sprintf(number, sizeof(number), "%d", token);
		ddlState_t state = {};
		if (DDL_MoveTo(&s_playerStatsRootState, &state, 3, "prestigeTokens", number, "tokenSpent"))
			changed += Raise(state, 1, stats);
		for (int t = 0; t < 4; ++t)
		{
			state = {};
			const unsigned value = t == 3;
			if (DDL_MoveTo(&s_playerStatsRootState, &state, 4, "prestigeTokens", number, "tokenType", types[t]) &&
			    state.member && Get(state, stats) != value)
				changed += DDL_SetInt(&state, int(value), stats) != 0;
		}
	}
	return changed;
}

void UnlockAll_f()
{
	const ControllerIndex_t controller = ControllerIndex_t(0);
	unsigned char *stats = nullptr;
	if (LiveStats_CanPerformStatOperation(controller) &&
	    LiveStorage_VerifyStatsPresent(controller, STATS_LOCATION_NORMAL, "live_unlock_all.cpp", "UnlockAll_f", 0))
		stats = LiveStorage_GetStatsBufferWithCaller(controller, STATS_LOCATION_NORMAL, true);
	if (!stats || !s_playerStatsRootState.ddl || s_challengeRowCount <= 0 || s_rankTableLast < 0)
	{
		Com_Printf(0, "unlockall: your stats aren't loaded yet; go Online first, then try again\n");
		return;
	}
	const int prestige = CL_GetMaxPrestige();
	int changed = RaiseGlobal("PLEVEL", prestige, stats);
	changed += RaiseGlobal("hasprestiged", 1, stats);
	changed += RaiseGlobal("RANKXP", s_rankTable.minXP[s_rankTableLast], stats);
	changed += RaiseGlobal("RANK", s_rankTable.rank[s_rankTableLast], stats);
	changed += RaiseItems(stats);
	changed += RaiseChallenges(stats);
	changed += SpendTokens(stats);
	LiveStorage_WritePlayerStats(controller);
	Com_Printf(0, "unlockall: %d stats raised (prestige %d, level %d, %d challenges)\n", changed, prestige,
	           s_rankTable.rank[s_rankTableLast] + 1, s_challengeRowCount);
}
}  // namespace

void UnlockAll_Register()
{
	static cmd_function_s command;
	Cmd_AddCommandInternal("unlockall", UnlockAll_f, &command);
}
#endif
