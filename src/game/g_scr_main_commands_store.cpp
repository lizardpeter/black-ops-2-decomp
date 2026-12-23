// game/g_scr_main.cpp, Store build: script commands every game mode shares, second part (g_scr_main_store.cpp has
// the first). Each comment gives the server's address and the Store MP's.
#define T6_SOURCE "game/g_scr_main.cpp"
#ifdef T6_STORE
#include "game/g_scr_main_store.h"

#include <stdlib.h>

#include "bgame/bg_unlockables_store.h"
#include "live/live_stats_store.h"

enum GameTypeSettingsType : int
{
	GAMETYPE_SETTINGS_HARDCORE_MODE = 7,
};

unsigned int SND_FindAliasId(const char *name);
bool GamerProfile_IsValidProfileVariable(const char *settingName);
bool GamerProfile_SetVariableFromString_Internal(const char *settingKey, ControllerIndex_t controllerIndex, int index,
                                                 const char *settingValue);
Weapon BG_GetViewmodelWeaponIndex(const playerState_s *ps);
int SV_GetClientStat(ClientNum_t clientNum, ddlState_t *searchState, ddlValue_t *result);
void SV_SetClientStat(ClientNum_t clientNum, ddlState_t *searchState, ddlValue_t value);
int DDL_Lookup_MoveTo(const ddlState_t *searchState, const char *name, ddlState_t *resultState);
unsigned int Com_GametypeSettings_GetUInt(GameTypeSettingsType setting);
void LiveStats_GameHistory_FinishMatch(ControllerIndex_t controllerIndex, int finishType, int kills, int deaths, int score,
                                       int scoreboardPosition, float teamScoreRatio);
int LiveStats_GetGameTypeIndex(const char *gameTypeRef, bool isHardcore);
const char *LiveStats_GetGameTypeName(int index);
const char *CL_GetGameTypeChallengeStatNameByName(const char *statName, int gameTypeIndex);
challengeTableRow_t *CL_FindFirstWeaponChallengeRow(int challengeType, int statNameHash, int itemIndex);
challengeTableRow_t *CL_GetNextCompletedChallenge(int oldValue, int currentValue, int oldRank, int rank,
                                                  challengeTableRow_t *challengeRow, int itemIndex);
int GScr_CallChallengeCallback(gentity_t *playerEnt, int itemIndex, challengeTableRow_t *challengeRow);
void GScr_AddPlayerStatInternal(gentity_t *playerEnt, ClientNum_t clientNum, const char *statName, statValue_t addValue);
void GScr_AddGameTypeStatMoreInternal(gentity_t *playerEnt, ClientNum_t clientNum, const char *statName,
                                      statValue_t addValue, ddlState_t *state, int gameTypeIndex);
statAddValue_t GScr_AddStatFromState(ddlState_t *state, ClientNum_t clientNum, statValue_t addValue);
gentity_t *G_FireGrenade(gentity_t *parent, vec3_t &start, vec3_t &velocity, Weapon grenadeWPID, unsigned char grenModel,
                         int rotate, int time);
extern ddlState_t g_statsGametypeState;
extern ddlState_t g_statsItemState;
extern const dvar_t *g_gametype;
extern const dvar_t *scr_disableStatTracking;
extern const dvar_t *scr_disableSetDStat;
extern const dvar_t *com_maxclients;
void GScr_AddRankXPToPlayerEnt(gentity_t *playerEnt, ClientNum_t clientNum, statValue_t addValue);
int Scr_GetTeamFlags(unsigned int firstTeam);
extern const dvar_t *scr_xpscale;
extern unsigned int store_doubleXPServerGroupMask;  // name made up: s_doubleXPData.serverXPGroupMask

// 00604930  game/g_scr_main.cpp:181 (1402BAA30)
void Scr_NetworkOriginError(const char *what, const vec3_t &origin)
{
	SCR_ERROR(va("Trying to spawn %s at position (%0.2f, %0.2f, %0.2f) will place it outside of map ranges that can be "
	             "sent across the network.\n Which given a map center (%0.2f, %0.2f, %0.2f) should be between (%0.2f, "
	             "%0.2f, %0.2f) to (%0.2f, %0.2f, %0.2f)\n",
	             what, origin.x, origin.y, origin.z, svs.mapCenter.x, svs.mapCenter.y, svs.mapCenter.z,
	             svs.mapCenter.x - 16384.0f, svs.mapCenter.y - 16384.0f, svs.mapCenter.z - 32768.0f,
	             svs.mapCenter.x + 16384.0f, svs.mapCenter.y + 16384.0f, svs.mapCenter.z + 32768.0f));
}

// 0060F4A0  game/g_scr_main.cpp:549 (1402BB050)
extern "C" int _Mtx_lock(void *mutex);  // std::mutex's
extern "C" int _Mtx_unlock(void *mutex);
namespace std
{
void _Throw_C_error(int code);
}
extern unsigned char store_scriptVectorMutex[];  // name made up: a std::mutex around the vectors' table
extern const vec3_t **store_scriptVectors;       // name made up: a vector by its 32-bit handle, only in the Store
long Scr_GetArrayValues_Vector(long paramnum, long array, vec3_t *vectors, long maxVectors, const char *context)
{
	int size = GetArraySize(SCRIPTINSTANCE_SERVER, array);
	if (size > maxVectors)
	{
		Scr_ParamError(SCRIPTINSTANCE_SERVER, paramnum,
		               va("contents of vector array are too large (must be <= %ld) (%s)", maxVectors, context));
		return 0;
	}
	for (int i = 0; i < size; ++i)
	{
		unsigned int id = GetArrayVariable(SCRIPTINSTANCE_SERVER, array, i);
		const ChildVariableValue *value = &gScrVarGlob[SCRIPTINSTANCE_SERVER].childVariableValue[id];
		if (value->type != VAR_VECTOR)
		{
			Scr_ParamError(SCRIPTINSTANCE_SERVER, paramnum, va("contents of array must be vectors (%s)", context));
			return 0;
		}
		unsigned int handle = value->u.value;
		if (int error = _Mtx_lock(store_scriptVectorMutex))
			std::_Throw_C_error(error);
		const vec3_t *vector = store_scriptVectors[handle];
		_Mtx_unlock(store_scriptVectorMutex);
		vectors[i] = *vector;
	}
	return size;
}

// 0060F650  game/g_scr_main.cpp:604 (1402BB1C0): the game reads the arguments and draws nothing
void GScr_linelist()
{
	vec3_t color;
	vec3_t points[256];
	switch (Scr_GetNumParam(SCRIPTINSTANCE_SERVER))
	{
	case 5:
		Scr_GetInt(SCRIPTINSTANCE_SERVER, 4);
		[[fallthrough]];
	case 4:
		Scr_GetInt(SCRIPTINSTANCE_SERVER, 3);
		[[fallthrough]];
	case 3:
		Scr_GetFloat(SCRIPTINSTANCE_SERVER, 2);
		[[fallthrough]];
	case 2:
		Scr_GetVector(SCRIPTINSTANCE_SERVER, 1, color);
		[[fallthrough]];
	case 1:
		Scr_GetArrayValues_Vector(0, Scr_GetObject(SCRIPTINSTANCE_SERVER, 0), points, 256, "line list");
		break;
	}
}

// 00606010  game/g_scr_main.cpp:2019 (1402BCDF0)
void Scr_RandomIntRange()
{
	int min = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	int max = Scr_GetInt(SCRIPTINSTANCE_SERVER, 1);
	if (max <= min)
		SCR_ERROR("RandomIntRange's second parameter must be greater than the first.\n");
	Scr_AddInt(SCRIPTINSTANCE_SERVER, irand(min, max));
}

// 00606070  game/g_scr_main.cpp:2044 (1402BCEC0)
void Scr_RandomFloatRange()
{
	float min = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0);
	float max = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 1);
	if (max <= min)
		SCR_ERROR("Scr_RandomFloatRange's second parameter must be greater than the first.\n");
	Scr_AddFloat(SCRIPTINSTANCE_SERVER, flrand(min, max));
}

// 00607440  game/g_scr_main.cpp:4141 (1402C0240)
float GetStatFromState(ClientNum_t clientNum, ddlState_t *state)
{
	ddlValue_t result;
	if (!state)
		return 0.0f;
	switch (state->member->type)
	{
	case 0:
	case 1:
	case 2:
		return static_cast<float>(SV_GetClientStat(clientNum, state, &result) ? result.uintValue : 0);
	case 3:
		return static_cast<float>(SV_GetClientStat(clientNum, state, &result) ? result.intValue : 0);
	case 5:
	case 6:
		return SV_GetClientStat(clientNum, state, &result) ? result.fixedPointValue : 0.0f;
	default:
		SCR_ERROR("GetStatValue: stat type undefined");
		return 0.0f;
	}
}

// 00607510  game/g_scr_main.cpp:4172 (1402C0320)
float GetPlayerStatValue(ClientNum_t clientNum, const char *statName)
{
	ddlState_t state;
	if (!DDL_MoveTo(&g_statsPlayerState, &state, 2, statName, "StatValue"))
	{
		SCR_ERROR("GetStatValue: path not found.");
		return 0.0f;
	}
	return GetStatFromState(clientNum, &state);
}

// live/live_stats.cpp's LiveStats_MoveToCurrentGameTypeStatPath and LiveStats_GetGameTypeString (inlined), for one
// value of a stat: the game type's group, "hc" before its name in hardcore
static int LiveStats_MoveToCurrentGameTypeStatPath(ddlState_t *resultState, const char *statName, const char *statType)
{
	char gameTypeString[1024];
	const char *gameType = Store_DvarGetString(g_gametype);
	const char *prefix = Com_GametypeSettings_GetUInt(GAMETYPE_SETTINGS_HARDCORE_MODE) ? "hc" : "";
	I_strncpyz(gameTypeString, va("%s%s", prefix, gameType), sizeof(gameTypeString));
	return DDL_MoveTo(&g_statsGametypeState, resultState, 3, gameTypeString, statName, statType);
}

// 00607550  game/g_scr_main.cpp:4185 (1402C0390)
float GetGameTypeStatValue(ClientNum_t clientNum, const char *statName)
{
	ddlState_t state;
	if (!LiveStats_MoveToCurrentGameTypeStatPath(&state, statName, "StatValue"))
	{
		SCR_ERROR("GetGameTypeStatValue: path not found.");
		return 0.0f;
	}
	return GetStatFromState(clientNum, &state);
}

// 006075A0  game/g_scr_main.cpp:4198 (inlined)
static void SetStatFromState(ClientNum_t clientNum, ddlState_t *state, float value)
{
	ddlValue_t result;  // the stats here are 32 bits: only that half is set
	switch (state->member->type)
	{
	case 0:
	case 1:
	case 2:
		result.uintValue = static_cast<unsigned int>(value);
		break;
	case 3:
		result.intValue = static_cast<int>(value);
		break;
	case 5:
	case 6:
		result.fixedPointValue = value;
		break;
	default:
		SCR_ERROR("SetStatFromState: stat type undefined");
		return;
	}
	SV_SetClientStat(clientNum, state, result);
}

// 00607670  game/g_scr_main.cpp:4228 (1402C04D0)
void SetPlayerStatValue(ClientNum_t clientNum, const char *statName, float value)
{
	ddlState_t state;
	if (!DDL_MoveTo(&g_statsPlayerState, &state, 2, statName, "StatValue"))
	{
		SCR_ERROR("GetStatValue: path not found.");
		return;
	}
	SetStatFromState(clientNum, &state, value);
}

// 006076C0  game/g_scr_main.cpp:4241 (1402C05C0)
void SetGameTypeStatValue(ClientNum_t clientNum, const char *statName, float value)
{
	ddlState_t state;
	if (!LiveStats_MoveToCurrentGameTypeStatPath(&state, statName, "StatValue"))
	{
		SCR_ERROR("GetStatValue: path not found.");
		return;
	}
	SetStatFromState(clientNum, &state, value);
}

// (1402C01A0)  name made up: one of UpdateStatRatio's three stat names (inlined in the server)
const char *UpdateStatRatio_GetStatName(unsigned int index)
{
	int type = Scr_GetType(SCRIPTINSTANCE_SERVER, index);
	if (type == VAR_STRING || type == VAR_INTEGER)
		return Scr_GetString(SCRIPTINSTANCE_SERVER, index);
	SCR_ERROR("UpdateStatRatio: Expected strings or integers only.");
	return nullptr;
}

// 006102E0  game/g_scr_main.cpp:4267 (1402C0790): the ratio of two stats, in thousandths, into a third
void GScr_UpdateStatRatio(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (!ent->client)
		SCR_ERROR("UpdateStatRatio: entity must be a player entity");
	if (Dvar_GetBool(scr_disableStatTracking) || !LiveStats_ShouldSetStats())
		return;
	unsigned int numParams = Scr_GetNumParam(SCRIPTINSTANCE_SERVER);
	const char *ratio = UpdateStatRatio_GetStatName(numParams - 3);
	const char *numerator = UpdateStatRatio_GetStatName(numParams - 2);
	const char *denominator = UpdateStatRatio_GetStatName(numParams - 1);
	ClientNum_t clientNum = static_cast<ClientNum_t>(ent->s.number);
	if (!ratio || !numerator || !denominator)
		return;
	float value = GetPlayerStatValue(clientNum, numerator);
	float divisor = GetPlayerStatValue(clientNum, denominator);
	SetPlayerStatValue(clientNum, ratio, value * 1000.0f / (divisor > 1.0f ? divisor : 1.0f));
	value = GetGameTypeStatValue(clientNum, numerator);
	divisor = GetGameTypeStatValue(clientNum, denominator);
	SetGameTypeStatValue(clientNum, ratio, value * 1000.0f / (divisor > 1.0f ? divisor : 1.0f));
}

// 00606DF0  game/g_scr_main.cpp:3104 (1402BEE30): down the stats by the first `numParams` arguments
int GScr_MoveToStatPath(ddlState_t *resultState, int numParams)
{
	if (numParams > 8)
	{
		SCR_ERROR("get/setdstat: path is too deep.");
		return 0;
	}
	const ddlState_t *searchState = &s_playerStatsRootState;
	for (int i = 0; i < numParams; ++i)
	{
		int type = Scr_GetType(SCRIPTINSTANCE_SERVER, i);
		if (type != VAR_STRING && type != VAR_INTEGER)
		{
			SCR_ERROR("get/setdstat: Expected strings or integers only.");
			return 0;
		}
		const char *name = Scr_GetString(SCRIPTINSTANCE_SERVER, i);
		if (!DDL_Lookup_MoveTo(searchState, name, resultState) || !name)
		{
			SCR_ERROR("MoveToStatPath could not build stat path.");
			return 0;
		}
		searchState = resultState;
	}
	return 1;
}

// 0060FBC0  game/g_scr_main.cpp:3160 (1402BEF80)
void GScr_GetDStat(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (!ent->client)
	{
		SCR_ERROR("getdstat: entity must be a player entity");
		Scr_AddInt(SCRIPTINSTANCE_SERVER, 0);
		return;
	}
	if (Com_SessionMode_IsMode(SESSIONMODE_SYSTEMLINK) || Com_GameMode_IsMode(GAMEMODE_LOCAL_SPLITSCREEN))
	{
		Scr_AddInt(SCRIPTINSTANCE_SERVER, 0);
		return;
	}
	ddlState_t state;
	if (!GScr_MoveToStatPath(&state, Scr_GetNumParam(SCRIPTINSTANCE_SERVER)))
	{
		SCR_ERROR("getdstat: can't find stat path");
		Scr_AddInt(SCRIPTINSTANCE_SERVER, 0);
		return;
	}
	ClientNum_t clientNum = static_cast<ClientNum_t>(ent->s.number);
	ddlValue_t value;
	switch (state.member->type)
	{
	case 0:
	case 1:
	case 2:
	case 3:
		Scr_AddInt(SCRIPTINSTANCE_SERVER, SV_GetClientStat(clientNum, &state, &value) ? value.intValue : 0);
		return;
	case 4:
		Scr_AddString(SCRIPTINSTANCE_SERVER,
		              va("%llu", SV_GetClientStat(clientNum, &state, &value) ? value.uint64Value : 0ull));
		return;
	case 5:
	case 6:
		Scr_AddString(SCRIPTINSTANCE_SERVER,
		              va("%f", SV_GetClientStat(clientNum, &state, &value) ? value.fixedPointValue : 0.0f));
		return;
	case 7:
		Scr_AddString(SCRIPTINSTANCE_SERVER, SV_GetClientStat(clientNum, &state, &value) ? value.stringPtr : "");
		return;
	default:
		SCR_ERROR("getdstat: stat type undefined");
		Scr_AddInt(SCRIPTINSTANCE_SERVER, 0);
		return;
	}
}

// 0060FD60  game/g_scr_main.cpp:3319 (1402BF1A0)
void GScr_GetDStatArrayCount(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (!ent->client)
	{
		SCR_ERROR("getdstat: entity must be a player entity");
	}
	ddlState_t state;
	int count = 0;
	if (!Com_SessionMode_IsMode(SESSIONMODE_SYSTEMLINK) && !Com_GameMode_IsMode(GAMEMODE_LOCAL_SPLITSCREEN) &&
	    GScr_MoveToStatPath(&state, Scr_GetNumParam(SCRIPTINSTANCE_SERVER)))
	{
		count = state.member->arraySize;
	}
	Scr_AddInt(SCRIPTINSTANCE_SERVER, count);
}

// 00607070  game/g_scr_main.cpp:3742 (1402BF810): the amount to add, the last of `numParams` arguments (0: of all)
statValue_t GetStatValueFromParams(unsigned int numParams)
{
	statValue_t addValue;
	addValue.integer64 = 0;
	if (!numParams)
		numParams = Scr_GetNumParam(SCRIPTINSTANCE_SERVER);
	switch (Scr_GetType(SCRIPTINSTANCE_SERVER, numParams - 1))
	{
	case VAR_FLOAT:
		addValue.value = Scr_GetFloat(SCRIPTINSTANCE_SERVER, numParams - 1);
		break;
	case VAR_INTEGER:
		addValue.integer = Scr_GetInt(SCRIPTINSTANCE_SERVER, numParams - 1);
		break;
	default:
		SCR_ERROR("addweaponstat: Expected floats or integers only.");
		break;
	}
	return addValue;
}

// 00610DE0  game/g_scr_main.cpp:5525 (1402C2F90)
void GScr_AddDStat(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (!ent->client)
		SCR_ERROR("AddDStat: entity must be a player entity");
	if (Dvar_GetBool(scr_disableSetDStat) || !LiveStats_ShouldSetStats())
		return;
	ddlState_t state;
	if (!GScr_MoveToStatPath(&state, Scr_GetNumParam(SCRIPTINSTANCE_SERVER) - 1))
		return;
	statValue_t addValue = GetStatValueFromParams(0);
	GScr_AddStatFromState(&state, static_cast<ClientNum_t>(ent->s.number), addValue);
}

// 00610BE0  game/g_scr_main.cpp:5389 (1402C2C30)
void GScr_AddPlayerStat(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (!ent->client)
		SCR_ERROR("AddPlayerStat: entity must be a player entity");
	if (Dvar_GetBool(scr_disableStatTracking) || !LiveStats_ShouldSetStats())
		return;
	statValue_t addValue = GetStatValueFromParams(0);
	unsigned int index = Scr_GetNumParam(SCRIPTINSTANCE_SERVER) - 2;
	int type = Scr_GetType(SCRIPTINSTANCE_SERVER, index);
	if (type != VAR_STRING && type != VAR_INTEGER)
	{
		SCR_ERROR("AddPlayerStat: Expected strings or integers only.");
		return;
	}
	const char *statName = Scr_GetString(SCRIPTINSTANCE_SERVER, index);
	GScr_AddPlayerStatInternal(ent, static_cast<ClientNum_t>(ent->s.number), statName, addValue);
}

// live/live_stats.cpp:10317 (inlined)
static int MoveToGameTypeStatPath(ddlState_t *resultState, const char *statName, int gameTypeIndex)
{
	const char *gameTypeName = LiveStats_GetGameTypeName(gameTypeIndex);
	return gameTypeName ? DDL_MoveTo(&g_statsGametypeState, resultState, 2, gameTypeName, statName) : 0;
}

// name made up: what GScr_AddGameTypeStatInternal does for the game type, then again for its hardcore form
static void AddGameTypeStatForIndex(gentity_t *playerEnt, ClientNum_t clientNum, const char *statName, statValue_t addValue,
                                    int gameTypeIndex)
{
	ddlState_t state;
	const char *challengeStatName = CL_GetGameTypeChallengeStatNameByName(statName, gameTypeIndex);
	if (challengeStatName && MoveToGameTypeStatPath(&state, challengeStatName, gameTypeIndex))
		GScr_AddGameTypeStatMoreInternal(playerEnt, clientNum, statName, addValue, &state, gameTypeIndex);
}

// 006081D0  game/g_scr_main.cpp:5307 (1402C2AB0)
void GScr_AddGameTypeStatInternal(gentity_t *playerEnt, ClientNum_t clientNum, const char *statName, statValue_t addValue)
{
	const char *gameType = Store_DvarGetString(g_gametype);
	int gameTypeIndex = LiveStats_GetGameTypeIndex(gameType, false);
	if (gameTypeIndex == -1)
		return;
	AddGameTypeStatForIndex(playerEnt, clientNum, statName, addValue, gameTypeIndex);
	if (!Com_GametypeSettings_GetUInt(GAMETYPE_SETTINGS_HARDCORE_MODE))
		return;
	gameTypeIndex = LiveStats_GetGameTypeIndex(gameType, true);
	if (gameTypeIndex != -1)
		AddGameTypeStatForIndex(playerEnt, clientNum, statName, addValue, gameTypeIndex);
}

// 00610CA0  game/g_scr_main.cpp:5426 (1402C2D80)
void GScr_AddPlayerStatWithGameTypeInternal(scr_entref_t entref, bool setGlobalStat)
{
	gentity_t *ent = GetEntity(entref);
	if (!ent->client)
		SCR_ERROR("AddPlayerStatWithGameType: entity must be a player entity");
	if (Dvar_GetBool(scr_disableStatTracking) || !LiveStats_ShouldSetStats())
		return;
	unsigned int numParams = Scr_GetNumParam(SCRIPTINSTANCE_SERVER);
	statValue_t addValue = GetStatValueFromParams(numParams);
	int type = Scr_GetType(SCRIPTINSTANCE_SERVER, numParams - 2);
	if (type != VAR_STRING && type != VAR_INTEGER)
	{
		SCR_ERROR("AddPlayerStatWithGameType: Expected strings or integers only.");
		return;
	}
	const char *statName = Scr_GetString(SCRIPTINSTANCE_SERVER, numParams - 2);
	ClientNum_t clientNum = static_cast<ClientNum_t>(ent->s.number);
	if (setGlobalStat)
		GScr_AddPlayerStatInternal(ent, clientNum, statName, addValue);
	GScr_AddGameTypeStatInternal(ent, clientNum, statName, addValue);
}

// 00610530  game/g_scr_main.cpp:4389 (1402C0AC0)
void GScr_GameHistoryFinishMatch(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (!ent->client)
		SCR_ERROR("setdstat: entity must be a player entity");
	if (Dvar_GetBool(scr_disableSetDStat) || !LiveStats_ShouldSetStats())
		return;
	int finishType = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	int kills = Scr_GetInt(SCRIPTINSTANCE_SERVER, 1);
	int deaths = Scr_GetInt(SCRIPTINSTANCE_SERVER, 2);
	int score = Scr_GetInt(SCRIPTINSTANCE_SERVER, 3);
	int scoreboardPosition = Scr_GetInt(SCRIPTINSTANCE_SERVER, 4);
	float teamScoreRatio = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 5);
	LiveStats_GameHistory_FinishMatch(static_cast<ControllerIndex_t>(ent->s.clientNum), finishType, kills, deaths, score,
	                                  scoreboardPosition, teamScoreRatio);
}

// 00610600  game/g_scr_main.cpp:4730 (1402C14D0): a gun at its highest level with the last mastery challenge done
void GScr_CheckWeaponMastery(gentity_t *playerEnt, ClientNum_t clientNum, int weaponStatIndex)
{
	challengeTableRow_t *row = CL_FindFirstWeaponChallengeRow(1, Com_HashString("mastery"), weaponStatIndex);
	if (!row)
		return;
	int rank = level.clients[clientNum].rank;  // G_GetClientRank
	row = CL_GetNextCompletedChallenge(0, 0x7FFFFFFF, rank, rank, row, weaponStatIndex);
	if (!row)
		return;
	ddlState_t state;  // LiveStats_MoveToWeaponStatPath
	if (!DDL_MoveTo(&g_statsItemState, &state, 4, va("%d", weaponStatIndex), "stats", row->challengeStatName,
	                "challengeValue"))
	{
		return;
	}
	unsigned char *stats = svs.clients[clientNum].stats;
	if (DDL_GetUInt(&state, stats) >= row->maxVal && BG_UnlockablesIsMaxLevelFromBuffer(stats, weaponStatIndex))
		GScr_CallChallengeCallback(playerEnt, weaponStatIndex, row);
}

// 0060F8E0  game/g_scr_main.cpp:2925 (1402BE830)
void GScr_GetNumChallengesComplete(scr_entref_t entref)
{
	ControllerIndex_t controllerIndex = Com_LocalClient_GetControllerIndex(Com_LocalClients_GetPrimary());
	unsigned char *buffer = Store_GetStatsBuffer(
	    controllerIndex, "d:\\workspace\\outrun\\t6\\pc\\dev\\code\\src\\game\\g_scr_main.cpp",
	    "GScr_GetNumChallengesComplete", 2928, STATS_LOCATION_NORMAL);
	GetEntity(entref);
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) != 1)
	{
		SCR_ERROR("AreAllMissionsAtScore: takes one parameter.");
		Scr_AddBool(SCRIPTINSTANCE_SERVER, 0);
		return;
	}
	const char *levelName = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	ddlState_t state;
	if (DDL_MoveTo(&s_playerStatsRootState, &state, 3, "PlayerLevelStats", levelName, "challengesComplete"))
		Scr_AddInt(SCRIPTINSTANCE_SERVER, DDL_GetUInt(&state, buffer));
}

// server/sv_client.cpp:434 and :446 (inlined)
static void SV_UploadStatsForClient(int clientNum)
{
	if (svs.clients[clientNum].header.state > 2)
		SV_SendServerCommand(&svs.clients[clientNum], SV_CMD_RELIABLE, "%c", 'n');
}
static void SV_UploadStats()
{
	int maxClients = Dvar_GetInt(com_maxclients);
	for (int i = 0; i < maxClients; ++i)
		SV_UploadStatsForClient(i);
}

// 006091C0  game/g_scr_main.cpp:6197 (1402C4C50)
void GScr_UploadStats()
{
	if (!Scr_GetNumParam(SCRIPTINSTANCE_SERVER))
	{
		SV_UploadStats();
		return;
	}
	gentity_t *ent = Scr_GetEntity(0);
	if (!ent->client)
	{
		SCR_ERROR("Non-player entity passed to UploadStats()");
		return;
	}
	if (ent->s.number < Dvar_GetInt(com_maxclients))
		SV_UploadStatsForClient(ent->s.number);
}

// 00607710  game/g_scr_main.cpp:4313 (1402C0910)
int GScr_GetWeaponStatIndex(unsigned int index, int *attachmentBits, int *weaponIdx)
{
	int type = Scr_GetType(SCRIPTINSTANCE_SERVER, index);
	if (type == VAR_STRING)
	{
		int itemIndex = G_GetBaseWeaponItemIndex(Scr_GetString(SCRIPTINSTANCE_SERVER, index), attachmentBits, weaponIdx);
		if (itemIndex != -1)
			return itemIndex;
		SCR_ERROR(va("addweaponstat: invalid weapon %s passed.", Scr_GetString(SCRIPTINSTANCE_SERVER, index)));
	}
	SCR_ERROR("addweaponstat: Expected strings or integers only.");
	return 0;
}

// 00607B70  game/g_scr_main.cpp:4620 (1402C0E90)
statValue_t GScr_GetXPScaled(ClientNum_t clientNum, statValue_t addValue)
{
	float scale = Dvar_GetFloat(scr_xpscale);
	// already scaled by the double XP event
	if (scale >= 1.0f && !(store_doubleXPServerGroupMask & svs.clients[clientNum].doubleXPGroupMask))
		return addValue;
	addValue.integer = static_cast<int>(static_cast<float>(addValue.integer) * scale + 0.5f);
	return addValue;
}

// 006106F0  game/g_scr_main.cpp:5003 (1402C20E0)
void GScr_AddRankXPValue(scr_entref_t entref)
{
	gentity_t *playerEnt = GetEntity(entref);
	if (!playerEnt->client)
	{
		SCR_ERROR("AddRankXPValue: entity must be a player entity");
		return;
	}
	statValue_t addValue;  // only its integer is set
	addValue.integer = atoi(Scr_GetString(SCRIPTINSTANCE_SERVER, 1));
	if (addValue.integer)
	{
		ClientNum_t clientNum = static_cast<ClientNum_t>(playerEnt->s.number);
		GScr_AddRankXPToPlayerEnt(playerEnt, clientNum, GScr_GetXPScaled(clientNum, addValue));
	}
}

// 00610760  game/g_scr_main.cpp:5044 (1402C2180)
void GScr_HasSeasonPass(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (!ent->client)
	{
		SCR_ERROR("HasSeasonPass: entity must be a player entity");
		return;
	}
	Scr_AddBool(SCRIPTINSTANCE_SERVER, (svs.clients[ent->s.number].doubleXPGroupMask & 0x8000) != 0);
}

// bgame/bg_misc.cpp:2001 (inlined): whether the network can send a position, around the middle of the map
static bool BG_ValidateOrigin(const vec3_t &origin, const vec3_t &mapCenter)
{
	int x = static_cast<int>(origin.x);
	int y = static_cast<int>(origin.y);
	int z = static_cast<int>(origin.z);
	return z <= static_cast<int>(mapCenter.z + 65536.0f) && z >= static_cast<int>(mapCenter.z - 65536.0f) &&
	       x <= static_cast<int>(mapCenter.x + 32768.0f) && x >= static_cast<int>(mapCenter.x - 32768.0f) &&
	       y <= static_cast<int>(mapCenter.y + 32768.0f) && y >= static_cast<int>(mapCenter.y - 32768.0f);
}

// 0060A040  game/g_scr_main.cpp:6987 (1402C6200)
void Scr_PlaySoundAtPosition()
{
	vec3_t origin;
	Scr_GetVector(SCRIPTINSTANCE_SERVER, 1, origin);
	if (!BG_ValidateOrigin(origin, svs.mapCenter))
		Scr_NetworkOriginError("sound", origin);
	// G_PlaySoundAliasAtPoint
	unsigned int alias = SND_FindAliasId(Scr_GetString(SCRIPTINSTANCE_SERVER, 0));
	if (alias)
	{
		gentity_t *ent = G_TempEntity(origin, 4);
		ent->r.svFlags |= SVF_BROADCAST;
		ent->s.loopSoundId = alias;
		ent->s.otherEntityNum = ENTITYNUM_WORLD;
	}
}

// 0060A180  game/g_scr_main.cpp:7073 (1402C6660)
void GScr_SetLocalProfileVar()
{
	const char *settingName = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	if (!GamerProfile_IsValidProfileVariable(settingName))
	{
		SCR_ERROR(va("Invalid profile variable name: %s\n", settingName));
		return;
	}
	const char *value = Scr_GetString(SCRIPTINSTANCE_SERVER, 1);
	GamerProfile_SetVariableFromString_Internal(
	    settingName, Com_LocalClient_GetControllerIndex(Com_LocalClients_GetPrimary()), -1, value);
}

// 0060A1E0  game/g_scr_main.cpp:7102 (1402C6730)
void GScr_SetLocalProfileArrayVar()
{
	const char *settingName = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	int index = Scr_GetInt(SCRIPTINSTANCE_SERVER, 1);
	const char *value = Scr_GetString(SCRIPTINSTANCE_SERVER, 2);
	if (!GamerProfile_IsValidProfileVariable(settingName))
	{
		SCR_ERROR(va("Invalid profile variable name: %s\n", settingName));
		return;
	}
	if (!GamerProfile_SetVariableFromString_Internal(
	        settingName, Com_LocalClient_GetControllerIndex(Com_LocalClients_GetPrimary()), index, value))
	{
		SCR_ERROR(va("Failed to set profile variable %s[%d] <- %s\n", settingName, index, value));
	}
}

// 00611200  game/g_scr_main.cpp:7921 (1402C74F0): nothing jams a player with perk 32, or a weapon that has it
void GScr_SetEMPJammed(scr_entref_t entref)
{
	enum { PERK_IMMUNE_EMP = 32, EF2_EMP_JAMMED = 0x80000, POF_EMP_JAMMED = 0x40 };  // descriptive
	gentity_t *ent = GetEntity(entref);
	if (!ent->client)
		SCR_ERROR("SetEMPJammed: Entity must be a player entity");
	playerState_s *ps = &ent->client->ps;
	if (!(ps->perks[PERK_IMMUNE_EMP >> 5] & 1) && !BG_WeaponHasPerk(BG_GetViewmodelWeaponIndex(ps), PERK_IMMUNE_EMP) &&
	    Scr_GetInt(SCRIPTINSTANCE_SERVER, 0))
	{
		ent->client->ps.otherFlags |= POF_EMP_JAMMED;
		ent->client->ps.eFlags2 |= EF2_EMP_JAMMED;
		return;
	}
	ent->client->ps.otherFlags &= ~POF_EMP_JAMMED;
	ent->client->ps.eFlags2 &= ~EF2_EMP_JAMMED;
}

// 0060B650  game/g_scr_main.cpp:8331 (1402C8040)
void Scr_GetSpawnerTeamArray()
{
	unsigned int teamFlags = Scr_GetTeamFlags(0);
	if (!teamFlags)
		SCR_ERROR("no team was specified - use getspawnerarray instead");
	Scr_MakeArray(SCRIPTINSTANCE_SERVER);
	for (int i = 0; i < level.num_entities; ++i)
	{
		gentity_t *ent = &level.gentities[i];
		if (ent->r.inuse && ent->s.eType == ET_ACTOR_SPAWNER && teamFlags >> (ent->spawnerTeam & 31) & 1)
		{
			Scr_AddEntity(ent);
			Scr_AddArray(SCRIPTINSTANCE_SERVER);
		}
	}
}

// 0060BFF0  game/g_scr_main.cpp:9446 (1402C94C0)
gentity_t *GetPlayerEntity(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (!ent->client)
	{
		const char *targetname = ent->targetname ? SL_ConvertToString(ent->targetname) : "<undefined>";
		SCR_ERROR(va("only valid on players; called on entity %i at %.0f %.0f %.0f classname %s targetname %s\n",
		             entref.entnum, ent->currentOrigin.x, ent->currentOrigin.y, ent->currentOrigin.z,
		             SL_ConvertToString(ent->classname), targetname));
	}
	return ent;
}

// 0060D460  game/g_scr_main.cpp:10343 (1402CAB20)
void ScrCmd_EnableLinkTo(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (ent->flags & FL_SUPPORTS_LINKTO)
		return;
	if (ent->s.eType != ET_GENERAL || ent->physicsObject)
	{
		Scr_ObjectError(SCRIPTINSTANCE_SERVER,
		                va("entity (classname: '%s', type: '%s') does not currently support enableLinkTo",
		                   SL_ConvertToString(ent->classname), store_entityTypeNames[ent->s.eType]));
	}
	ent->flags |= FL_SUPPORTS_LINKTO;
}

// 0060DA30  game/g_scr_main.cpp:10598 (1402CB1A0)
void CheckTimes(float *totalTime, float accelTime, float decelTime)
{
	if (*totalTime < 0.0f)
		SCR_ERROR("total time must be non negative");
	if (accelTime < 0.0f)
		SCR_ERROR("acceleration time must be non negative");
	if (decelTime < 0.0f)
		SCR_ERROR("deceleration time must be non negative");
	if (accelTime + decelTime > *totalTime)
	{
		float rounded = *totalTime + 1.0000005f;
		if (accelTime + decelTime > rounded)
			SCR_ERROR("accel time plus decel time is greater than total time");
		else
			*totalTime = rounded;
	}
}

// name made up: GetPlayerEntity's shorter form with no classname (inlined)
static gentity_t *GetPlayerEntityNoWorld(scr_entref_t entref)
{
	if (entref.classnum)
	{
		Scr_ObjectError(SCRIPTINSTANCE_SERVER, "not an entity");
		return nullptr;
	}
	gentity_t *ent = &g_entities[entref.entnum];
	if (!ent->client)
		Scr_ObjectError(SCRIPTINSTANCE_SERVER, va("entity %i is not a player", entref.entnum));
	return ent;
}

// 0060E850  game/g_scr_main.cpp:11153 (1402CC230)
void ScrCmd_PlayerLinkedSetUseBaseAngleForViewClamp(scr_entref_t entref)
{
	gentity_t *ent = GetPlayerEntityNoWorld(entref);
	if (!ent->tagInfo)
		SCR_ERROR("Player is not linked.");
	if (!(ent->client->ps.linkFlags & 4))
		SCR_ERROR("Player must be linked using PlayerLinkWeaponViewToDelta()");
	ent->client->link_useBaseAnglesForViewClamp = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0) != 0;
}

// 0060CD90  game/g_scr_main.cpp:10037 (1402CA410)
void GScr_Launch(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	vec3_t velocity;
	Scr_GetVector(SCRIPTINSTANCE_SERVER, 0, velocity);
	if (!IsFinite(velocity.x) || !IsFinite(velocity.y) || !IsFinite(velocity.z))
	{
		SCR_ERROR(va("invalid velocity parameter in launch command: %f %f %f", velocity.x, velocity.y, velocity.z));
	}
	ent->s.lerp.pos.trType = TR_GRAVITY;
	ent->s.lerp.pos.trTime = level.time;
	ent->s.lerp.pos.trDelta = velocity;
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) > 1)
	{
		vec3_t angularVelocity;
		Scr_GetVector(SCRIPTINSTANCE_SERVER, 1, angularVelocity);
		ent->s.lerp.apos.trType = TR_LINEAR;
		ent->s.lerp.apos.trTime = level.time;
		ent->s.lerp.apos.trDelta = angularVelocity;
	}
	ent->physicsObject = true;
	if (ent->s.eType != ET_MISSILE)
	{
		ent->contents = 0;
		SV_LinkEntity(ent);
	}
}

// 0060E960  game/g_scr_main.cpp:11201 (1402CC360)
void ScrCmd_MagicGrenadeType(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	Weapon weapon = BG_GetWeaponForFullName(Scr_GetString(SCRIPTINSTANCE_SERVER, 0), G_GetWeaponForName_Internal);
	if (bg_weaponVariantDefs[weapon.weaponIdx]->weapDef->weapType != WEAPTYPE_GRENADE)
		SCR_ERROR("MagicGrenadeManual invalid weapon type specified.\n");
	vec3_t origin;
	vec3_t velocity;
	Scr_GetVector(SCRIPTINSTANCE_SERVER, 1, origin);
	Scr_GetVector(SCRIPTINSTANCE_SERVER, 2, velocity);
	int time = 5000;
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) == 4)
		time = static_cast<int>(Scr_GetFloat(SCRIPTINSTANCE_SERVER, 3) * 1000.0f);
	Scr_AddEntity(G_FireGrenade(ent, origin, velocity, weapon, 0, 1, time));
}

// 0060EA70  game/g_scr_main.cpp:11247 (1402CC4A0)
void GScr_StartFadingBlur(scr_entref_t entref)
{
	float blur = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0);
	float time = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 1);
	if (time < 0.0f)
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 1, "Time must be positive");
	int milliseconds = static_cast<int>(time * 1000.0f);
	if (blur < 0.0f)
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, "Blur value must be greater than 0");
	ClientNum_t clientNum = EffectClientNum(entref, "setblur() called on an invalid client entity.\n");
	SV_GameSendServerCommand(clientNum, SV_CMD_RELIABLE, va("%c %i %f", 'd', milliseconds, blur));
}

// 0060ECF0  game/g_scr_main.cpp:11394 (1402CC8D0)
void ScrCmd_SetVisionSetForPlayer(scr_entref_t entref)
{
	gentity_t *ent = GetPlayerEntityNoWorld(entref);
	int duration = 0;
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) == 1)
		duration = 1000;
	else if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) == 2)
		duration = static_cast<int>(Scr_GetFloat(SCRIPTINSTANCE_SERVER, 1) * 1000.0f);
	else
		SCR_ERROR("Incorrect number of parameters.\n");
	const char *name = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	SV_GameSendServerCommand(static_cast<ClientNum_t>(ent->s.clientNum), SV_CMD_RELIABLE,
	                         va("%c %s %d", 'o', name, duration));
}

// (1402BCA30). The last two tests are the wrong way round in the original: "animscript"
// gives the code state's number, "codestate" and any other name the animation scripts', and no name is refused
int Com_DevhostSystemForName(const char *name)
{
	enum { DEVHOST_ENTINFO = 10, DEVHOST_ANIMSCRIPT = 11, DEVHOST_CODESTATE = 12 };  // names made up
	if (!I_stricmp(name, "entinfo"))
		return DEVHOST_ENTINFO;
	if (I_stricmp(name, "animscript"))
		return DEVHOST_ANIMSCRIPT;
	if (I_stricmp(name, "codestate"))
		return DEVHOST_CODESTATE;
	return -1;  // never
}

// client/con_channels.cpp: the consoles' channels
struct openChannel_t  // name made up: the element type of PrintChannelGlob.openChannels
{
	char name[32];
	bool allowScript;
};
struct PrintChannelGlob
{
	openChannel_t openChannels[256];
};
static_assert(sizeof(openChannel_t) == 0x21, "PrintChannelGlob.openChannels");
extern PrintChannelGlob pcGlob;

static bool Con_IsChannelOpen(int channel)
{
	return static_cast<unsigned int>(channel) < 256 && pcGlob.openChannels[channel].name[0];
}
static bool Con_GetChannel(const char *name, int *channel)
{
	int i;
	for (i = 0; i < 256; ++i)
	{
		if (pcGlob.openChannels[i].name[0] && !I_stricmp(name, pcGlob.openChannels[i].name))
			break;
	}
	*channel = i;
	return i < 256;
}
static bool Con_ScriptHasPermission(int channel)
{
	return Con_IsChannelOpen(channel) && pcGlob.openChannels[channel].allowScript;
}

// 00604AA0  game/g_scr_main.cpp:306 (1402BAC40)
void GScr_printChannelSet()
{
	int oldChannel = level.scriptPrintChannel;
	int channel = 0;
	bool isOpen = false;
	int type = Scr_GetType(SCRIPTINSTANCE_SERVER, 0);
	if (type == VAR_STRING)
	{
		isOpen = Con_GetChannel(Scr_GetString(SCRIPTINSTANCE_SERVER, 0), &channel);
	}
	else if (type == VAR_INTEGER)
	{
		channel = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
		isOpen = Con_IsChannelOpen(channel);
	}
	if (!isOpen)
	{
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, "Invalid Print Channel");
		return;
	}
	if (!Con_ScriptHasPermission(channel))
	{
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, "Script does not have permission to print to this channel");
		return;
	}
	level.scriptPrintChannel = channel;
	Scr_AddInt(SCRIPTINSTANCE_SERVER, oldChannel);
}
#endif
