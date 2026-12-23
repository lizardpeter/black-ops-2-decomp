// game/g_scr_main.cpp and game_mp/g_scr_main_mp.cpp, Store build: what the functions scripts call share, most of it
// inlined at every use there.
#pragma once
#ifdef T6_STORE
#include "game/g_script.h"
#include "server/server.h"
#include "universal/dvar.h"

Weapon BG_GetWeaponForFullName(const char *name, Weapon (*lookup)(const char *));
Weapon G_GetWeaponForName_Internal(const char *name);
gentity_t *G_TempEntity(const vec3_t &origin, int event);
void Scr_NetworkOriginError(const char *what, const vec3_t &origin);
int G_GetBaseWeaponItemIndex(const char *weaponName, int *attachmentBits, int *weaponIdx);
void Cbuf_AddText(LocalClientNum_t localClientNum, const char *text);
void SV_SetConfigstring(int index, const char *val);
bool BG_WeaponHasPerk(Weapon weapon, unsigned int perkIndex);
int G_ModelIndex(const char *name);

enum
{
	EF_INVISIBLE = 0x20,        // LerpEntityState.eFlags; descriptive, ScrCmd_ShowToPlayer clears it
	FL_DYNAMICPATH = 0x800,     // gentity_t.flags: Path_IsDynamicBlockingEntity
	FL_SUPPORTS_LINKTO = 0x1000,
	SVF_BROADCAST = 0x8,        // entityShared_t.svFlags
	TR_LINEAR = 3,
	TR_GRAVITY = 6,
	ET_GENERAL = 0,
	ET_PLAYER_CORPSE = 2,
	ET_ITEM = 3,
	ET_PLAYER_INVISIBLE = 5,
	ET_FX = 8,
	ET_STREAMER_HINT = 0x13,
	MAX_CLIENTS = 18,
	CON_CONNECTED = 2,
};

extern const char *store_entityTypeNames[];  // name made up: G_GetEntityTypeName's table

// qcommon/com_gamemodes.cpp (inlined)
extern "C" unsigned int store_143ED8224;  // sGameModeState
enum eGameModes
{
	GAMEMODE_LOCAL_SPLITSCREEN = 2,
	GAMEMODE_LEAGUE_MATCH = 6,
};
inline bool Com_GameMode_IsMode(eGameModes mode)
{
	return (store_143ED8224 & (1u << mode)) != 0;
}

// live/live_stats.cpp:429 (inlined; the test for Zombies is gone from the multiplayer exe): a public online game
inline bool LiveStats_ShouldSetStats()
{
	return Com_SessionMode_IsMode(SESSIONMODE_ONLINE) && !Com_SessionMode_IsMode(SESSIONMODE_PRIVATE);
}

// 006343C0  game_mp/g_spawn_mp.cpp:1177 (inlined): argument `index`, nullptr when it isn't an entity
inline gentity_t *Scr_GetEntity(unsigned int index)
{
	scr_entref_t entref = Scr_GetEntityRef(SCRIPTINSTANCE_SERVER, index);
	if (entref.classnum)
	{
		Scr_ParamError(SCRIPTINSTANCE_SERVER, index, "not an entity");
		return nullptr;
	}
	return &g_entities[entref.entnum];
}

// game_mp/g_spawn_mp.cpp's Scr_AddEntity (inlined)
inline void Scr_AddEntity(const gentity_t *ent)
{
	Scr_AddObject(SCRIPTINSTANCE_SERVER,
	              Scr_GetEntityId(SCRIPTINSTANCE_SERVER, ent->s.number, 0, Com_LocalClients_GetPrimary()));
}

// 00847450  clientscript/cscr_vm.cpp (inlined, without its asserts): room for one more returned value
void Sys_Error(const char *error, ...);
inline VariableValue *IncInParam(scriptInstance_t inst)
{
	Scr_ClearOutParams(inst);
	if (gScrVmPub[inst].top == gScrVmPub[inst].maxstack)
		Sys_Error("Internal script stack overflow");
	++gScrVmPub[inst].inparamcount;
	return ++gScrVmPub[inst].top;
}

// clientscript/cscr_vm.cpp's Scr_GetType (inlined)
inline int Scr_GetType(scriptInstance_t inst, unsigned int index)
{
	if (index < gScrVmPub[inst].outparamcount)
		return (gScrVmPub[inst].top - index)->type;
	Scr_Error(inst, va("parameter %d does not exist", index + 1));
	return VAR_UNDEFINED;
}

// universal/dvar.cpp's Dvar_GetString (inlined): "" for a dvar that isn't there, and for an enumeration without names
inline const char *Store_DvarGetString(const dvar_t *dvar)
{
	if (!dvar)
		return "";
	if (dvar->type != DVAR_TYPE_ENUM)
		return dvar->current.string;
	if (!dvar->domain.enumeration.stringCount)
		return "";
	return dvar->domain.enumeration.strings[dvar->current.integer];
}

// universal/com_math.cpp's irand and flrand (inlined)
extern unsigned int holdrand;
inline int irand(int min, int max)
{
	holdrand = holdrand * 214013 + 2531011;
	return static_cast<int>(static_cast<long long>(holdrand >> 17) * (max - min) >> 15) + min;
}
inline float flrand(float min, float max)
{
	holdrand = holdrand * 214013 + 2531011;
	return static_cast<float>(static_cast<int>(holdrand >> 17)) * (max - min) * (1.0f / 32768.0f) + min;
}

// game/g_utils's G_SetOrigin (inlined): where the entity is, and standing still there
inline void G_SetOrigin(gentity_t *ent, const vec3_t &origin)
{
	ent->s.lerp.pos.trBase = origin;
	ent->s.lerp.pos.trType = 0;
	ent->s.lerp.pos.trTime = 0;
	ent->s.lerp.pos.trDuration = 0;
	ent->s.lerp.pos.trDelta.x = 0.0f;
	ent->s.lerp.pos.trDelta.y = 0.0f;
	ent->s.lerp.pos.trDelta.z = 0.0f;
	ent->currentOrigin = origin;
}

// game_mp/g_utils_mp.cpp's G_FindConfigstringIndex for the names kept in lower case (inlined), which makes a new one:
// where `name` is among the `max` configstrings from `start` on. A full list stops the server.
unsigned int SL_FindLowercaseString(const char *str);
inline int G_FindLowercaseConfigstringIndex(const char *name, int start, int max)
{
	if (!name || !*name)
		return 0;
	unsigned int stringValue = SL_FindLowercaseString(name);
	int i;
	for (i = 1; i < max; ++i)
	{
		unsigned int configstring = sv.configstrings[start + i];
		if (configstring == scr_const._)
			break;
		if (configstring == stringValue)
			return i;
	}
	if (i == max)
		Com_Error(ERR_DROP, "\x15G_FindConfigstringIndex: overflow (%d): '%s'", start, name);
	SV_SetConfigstring(start + i, name);
	return i;
}
// 006ED3A0  server_mp/sv_init_mp.cpp:285 (inlined)
inline void SV_GetConfigstring(int index, char *buffer, int bufferSize)
{
	if (static_cast<unsigned int>(index) >= 2805)
		Com_Error(ERR_DROP, "\x15SV_GetConfigstring: bad index %i\n", index);
	I_strncpyz(buffer, SL_ConvertToString(sv.configstrings[index]), bufferSize);
}
enum
{
	CS_SHELLSHOCKS = 0x7FA,
	CS_SCRIPT_MENUS = 0x80A,
	MAX_SHELLSHOCKS = 16,
	MAX_CONFIGSTRINGS = 2805,
};

// game_mp/g_scr_main_mp.cpp: what the game type scripts and the animation trees leave behind
struct gameTypeScript_t
{
	char pszScript[64];
	char pszName[64];
	int bTeamBased;
};
static_assert(sizeof(gameTypeScript_t) == 0x84, "gameTypeScript_t");
struct corpseInfo_t
{
	XAnimTree_s *tree;
	int entnum;
	unsigned char unknownC[0x888 - 0xC];
};
static_assert(sizeof(corpseInfo_t) == 0x888, "corpseInfo_t (Store)");
struct scr_data_t
{
	unsigned char unknown0[0xC8];
	struct
	{
		int iNumGameTypes;
		gameTypeScript_t list[32];
	} gametype;
	unsigned char unknown114C[0x5FA0 - 0x114C];
	corpseInfo_t playerCorpseInfo[4];
};
static_assert(__builtin_offsetof(scr_data_t, gametype.list) == 0xCC, "scr_data_t.gametype.list");
static_assert(__builtin_offsetof(scr_data_t, playerCorpseInfo) == 0x5FA0, "scr_data_t.playerCorpseInfo");
extern scr_data_t g_scr_data;

// live/live_sessions.cpp: the session the server's players are in
struct SessionUser
{
	bool registered;
	unsigned __int64 xuid;
	unsigned char unknown10[0x48 - 0x10];
};
struct SessionData
{
	unsigned char unknown0[0x68];
	SessionUser users[19];
};
static_assert(sizeof(SessionUser) == 0x48, "SessionUser");
extern SessionData g_serverSession;

// live/live_stats.h: a stat's value and what is added to it
union statValue_t
{
	int integer;
	unsigned int unsignedInt;
	long long integer64;
	unsigned long long unsignedInt64;
	float value;
};
union ddlValue_t
{
	int intValue;
	unsigned int uintValue;
	unsigned long long uint64Value;
	float fixedPointValue;
	const char *stringPtr;
};
// name made up: the player a view effect is for, -1 (every client) after the error
inline ClientNum_t EffectClientNum(scr_entref_t entref, const char *error)
{
	gentity_t *ent = GetEntity(entref);
	if (ent && ent->r.inuse && ent->client)
		return static_cast<ClientNum_t>(ent->s.number);
	SCR_ERROR(error);
	return INVALID_CLIENT_INDEX;
}

// universal/com_math.h's IS_NAN's test (inlined): neither an infinity nor not a number
inline bool IsFinite(float value)
{
	unsigned int bits;
	__builtin_memcpy(&bits, &value, sizeof(bits));
	return (bits & 0x7F800000) != 0x7F800000;
}
// what GScr_AddStatFromState did
struct statAddValue_t
{
	statValue_t originalValue;
	statValue_t currentValue;
	unsigned int varType;  // ddlPrimitiveTypes_e
};
static_assert(sizeof(statAddValue_t) == 0x18, "statAddValue_t");

// universal/q_shared.cpp's Com_HashString without a length (inlined)
extern "C" int tolower(int c);
inline int Com_HashString(const char *name)
{
	int hash = 0x1505;
	for (; name && *name; ++name)
		hash = 33 * hash + tolower(*name);
	return name ? hash : 0;
}
// clientscript/cscr_variable.cpp's array access (inlined): keys are biased by MAX_ARRAYINDEX
unsigned int GetVariable(scriptInstance_t inst, unsigned int parentId, unsigned int name);
inline unsigned int GetArrayVariable(scriptInstance_t inst, unsigned int parentId, unsigned int index)
{
	return GetVariable(inst, parentId, (index - MAX_ARRAYINDEX) & 0xFFFFFF);
}
inline unsigned int GetArraySize(scriptInstance_t inst, unsigned int id)
{
	return gScrVarGlob[inst].objectVariableValue[id].u.f.next;
}
#endif
