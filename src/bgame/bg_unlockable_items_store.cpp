// bgame/bg_unlockable_items.cpp (Store builds): the unlock tokens and the custom classes' loadouts.
#ifdef T6_STORE

#include "qcommon/com_gamemodes_store.h"
#include "bgame/bg_unlockables_store.h"
#include "live/live_stats_store.h"
#include "universal/q_parse_store.h"

// 004106E0  bgame/bg_unlockable_items.cpp:69 (1400B3E60). The Store folds the filename into the function.
void BG_UnlockablesBuildUnlockMapping()
{
	// B1005: group counts survive another load, even though the mappings are reset.
	memset(s_unlockableItemsShared.unlockMappings, 0, sizeof(s_unlockableItemsShared.unlockMappings));
	const StringTable *table;
	StringTable_GetAsset("mp/unlockmapping.csv", &table);
	if (!table)
		return;

	for (int &index : s_unlockableItemsShared.itemGroupToUnlock)
		index = -1;
	for (int index = 0; index < 20; ++index)
	{
		const int row = StringTable_LookupRowNumForValue(table, 0, va("%d", index));
		if (row == -1)
			continue;
		unlockMapping_t &mapping = s_unlockableItemsShared.unlockMappings[index];
		mapping.name = StringTable_GetColumnValueForRow(table, row, 2);
		mapping.stringRef = StringTable_GetColumnValueForRow(table, row, 3);
		const char *groups = StringTable_GetColumnValueForRow(table, row, 1);
		if (!*groups)
			continue;

		Com_BeginParseSession("grouplist");
		ParseThreadInfo *parse = Com_GetParseThreadInfo();
		parse->parseInfo[parse->parseInfoNum].spaceDelimited = false;
		for (;;)
		{
			const char *name = Com_ParseOnLine(&groups);
			if (!groups || !name)
				break;
			const itemGroup_t group = BG_UnlockablesGetItemGroupFromName(name);
			if (static_cast<unsigned>(group) < ITEMGROUP_COUNT)
			{
				s_unlockableItemsShared.itemGroupToUnlock[group] = index;
				++s_unlockableItemsShared.itemGroupCount[index];
			}
		}
		parse = Com_GetParseThreadInfo();
		if (!parse->parseInfoNum)
			Com_Error(ERR_FATAL, "\x15" "Com_EndParseSession: session underflow");
		--parse->parseInfoNum;
	}
}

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

extern unsigned char s_currentGametypeSettings[];
extern ddlState_t s_gametypeSettingsCacStates[];  // name made up: the preset classes of each team
extern int s_currentPresetClassTeam;              // 10: no team's, the player's own classes are changed
extern ddlState_t g_gamerProfileCacState;         // names made up: the classes in the profile on this machine
extern unsigned char g_gamerProfiles[][0x7D3];
enum GameTypeSettingsType : int;
unsigned int Com_GametypeSettings_GetUInt(GameTypeSettingsType setting);
struct cg_t;
extern cg_t *cgArray;

// 00410F90  bgame/bg_unlockable_items.cpp:411 (1400B45D0): where a player's classes are, or the match's preset ones
const CACRoot BG_UnlockablesGetLocalCACRoot(ControllerIndex_t controllerIndex, loadoutClass_t customClass)
{
	enum
	{
		TEAM_NUM_TEAMS = 10,
		CLASS_PRESET_FIRST = 10,
		CLASS_PRESET_COUNT = 5,
		SETTING_TEAM_COUNT = 4,
		SETTING_PRESET_CLASSES_PER_TEAM = 5,
	};
	CACRoot root;
	int team = 0;
	if ((unsigned int)(customClass - CLASS_PRESET_FIRST) < CLASS_PRESET_COUNT)
	{
		if (Com_GametypeSettings_GetUInt((GameTypeSettingsType)SETTING_TEAM_COUNT) > 1 &&
		    Com_GametypeSettings_GetUInt((GameTypeSettingsType)SETTING_PRESET_CLASSES_PER_TEAM))
		{
			// cg_t's clientNum and bgs.clientinfo[].team
			const char *cg = reinterpret_cast<const char *>(cgArray);
			team = *reinterpret_cast<const int *>(cg + 0x6B988 + 0x870 * *reinterpret_cast<const int *>(cg) + 0x2C);
		}
	}
	else
	{
		team = s_currentPresetClassTeam;  // Com_GametypeSettings_GetCurrentPresetClassTeam, inlined
		if (team == TEAM_NUM_TEAMS)
		{
			if (Com_SessionMode_IsMode(SESSIONMODE_SYSTEMLINK) || Com_GameMode_IsMode(GAMEMODE_LOCAL_SPLITSCREEN))
			{
				root.buffer = g_gamerProfiles[controllerIndex];
				root.rootState = &g_gamerProfileCacState;
				return root;
			}
			// LiveStats_GetCACRoot, inlined
			ddlState_t *state = Com_GameMode_IsMode(GAMEMODE_LEAGUE_MATCH)    ? &g_statsLeagueCacState
			                    : Com_GameMode_IsMode(GAMEMODE_PRIVATE_MATCH) ? &g_statsCustomMatchCacState
			                                                                  : &g_statsCacState;
			root.buffer = Store_GetStatsBuffer(controllerIndex,
			                                   "d:\\workspace\\outrun\\t6\\pc\\dev\\code\\src\\live\\live_stats.cpp",
			                                   "LiveStats_GetCACRoot", 0x1FB9, STATS_LOCATION_NORMAL);
			root.rootState = state;
			return root;
		}
	}
	root.buffer = s_currentGametypeSettings;
	root.rootState = &s_gametypeSettingsCacStates[team];
	return root;
}
#endif
