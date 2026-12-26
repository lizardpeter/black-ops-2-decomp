// game_mp/g_scr_main_mp.cpp: loadout item and allocation queries.
#ifdef T6_STORE
#include "game/g_script_args_store.h"
#include "bgame/bg_unlockables_store.h"
#include "live/live_stats_store.h"
#include "qcommon/com_gamemodes_store.h"

bool IsItemLockedForChallenge(scr_entref_t entref, int itemIndex, bool checkPurchased);
int GScr_GetLoadoutItemIndex(scr_entref_t entref);
int BG_UnlockablesGetUsedAllocation(const CACRoot &root, loadoutClass_t customClass);
extern unsigned char s_currentGametypeSettings[];
extern ddlState_t s_gametypeSettingsCacStates[];
extern ddlState_t g_gamerProfileCacState;
enum GameTypeSettingsType : int;
unsigned Com_GametypeSettings_GetUInt(GameTypeSettingsType setting);
static_assert(__builtin_offsetof(client_t, stats) == 0x40498, "client_t.stats");
static_assert(sizeof(ddlState_t) == 0x20, "ddlState_t");

// 00624A50  game_mp/g_scr_main_mp.cpp:12330 (1402E78A0)
CACRoot Scr_GetCACRoot(gentity_t *ent, loadoutClass_t customClass)
{
	if (customClass >= DEFAULT_CLASS_FIRST && customClass < TOTAL_CLASS_COUNT)
	{
		constexpr auto presetClassesPerTeam = static_cast<GameTypeSettingsType>(5);
		int team = 0;
#ifndef T6_STORE_ZM
		constexpr auto teamCount = static_cast<GameTypeSettingsType>(4);
		if (Com_GametypeSettings_GetUInt(teamCount) > 1)
#endif
		{
			if (Com_GametypeSettings_GetUInt(presetClassesPerTeam))
				team = ent->client->team;
		}
		return {s_currentGametypeSettings, &s_gametypeSettingsCacStates[team]};
	}

	unsigned char *buffer = svs.clients[ent->s.number].stats;
	if (Com_SessionMode_IsMode(SESSIONMODE_SYSTEMLINK) || Com_GameMode_IsMode(GAMEMODE_LOCAL_SPLITSCREEN))
		return {buffer, &g_gamerProfileCacState};
	if (Com_GameMode_IsMode(GAMEMODE_LEAGUE_MATCH))
		return {buffer, &g_statsLeagueCacState};
	if (Com_GameMode_IsMode(GAMEMODE_PRIVATE_MATCH))
		return {buffer, &g_statsCustomMatchCacState};
	return {buffer, &g_statsCacState};
}

// 00624810  g_scr_main_mp.cpp:12173 (1402E7400)
void GScr_IsItemPurchased(scr_entref_t entref)
{
	// B1027: the purchase query reports the lock query's name on an argument error.
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) != 1)
	{
		SCR_ERROR("isItemLocked: takes one parameter.");
		Scr_AddBool(SCRIPTINSTANCE_SERVER, false);
		return;
	}
	int index = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	Scr_AddBool(SCRIPTINSTANCE_SERVER, !IsItemLockedForChallenge(entref, index, true));
}

// 00624880  g_scr_main_mp.cpp:12188 (1402E74A0)
void GScr_IsItemLocked(scr_entref_t entref)
{
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) != 1)
	{
		SCR_ERROR("isItemLocked: takes one parameter.");
		Scr_AddBool(SCRIPTINSTANCE_SERVER, true);
		return;
	}
	int index = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	Scr_AddBool(SCRIPTINSTANCE_SERVER, IsItemLockedForChallenge(entref, index, false));
}

// 00624F30  g_scr_main_mp.cpp:12510 (1402E8100)
void GScr_GetLoadoutItem(scr_entref_t entref)
{
	Scr_AddInt(SCRIPTINSTANCE_SERVER, GScr_GetLoadoutItemIndex(entref));
}

// 00624F50  g_scr_main_mp.cpp:12529 (1402E8160)
void GScr_GetLoadoutItemRef(scr_entref_t entref)
{
	int index = GScr_GetLoadoutItemIndex(entref);
	const char *ref = index == -1 ? nullptr : BG_UnlockablesGetColStringForItemIndex(index, 4);
	Scr_AddString(SCRIPTINSTANCE_SERVER, ref ? ref : "weapon_null_mp");
}

// 00625710  g_scr_main_mp.cpp:12797 (1402E8C50)
void GScr_GetLoadoutAllocation(scr_entref_t entref)
{
	gentity_t *entity = GetEntity(entref);
	// B1027: this diagnostic also names another script function.
	if (!entity->client)
		SCR_ERROR("getloadoutitem: entity must be a player entity");
	auto customClass = static_cast<loadoutClass_t>(Scr_GetInt(SCRIPTINSTANCE_SERVER, 0));
	CACRoot root = Scr_GetCACRoot(entity, customClass);
	Scr_AddInt(SCRIPTINSTANCE_SERVER, BG_UnlockablesGetUsedAllocation(root, customClass));
}

// 0062A990  g_scr_main_mp.cpp:16993 (1402F0DC0)
void GScr_GetPregameClass(scr_entref_t entref)
{
	// GScr_GetPregameTeam shares this body at 0062A990 and both Store method tables fold it too.
	(void)entref;
	Scr_AddUndefined(SCRIPTINSTANCE_SERVER);
}
#endif
