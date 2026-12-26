// game_mp/g_scr_main_mp.cpp, Store build: multiplayer's script commands, third part: what a level names before it starts
// (menus, icons), turrets, bombs, the league's result. Each comment gives the server's address and the Store MP's.
#define T6_SOURCE "game_mp/g_scr_main_mp.cpp"
#ifdef T6_STORE
#include <string.h>
#include "game/g_scr_main_store.h"
#include "game/g_script_args_store.h"

gentity_t *G_TempEntity(const vec3_t &origin, int event);
gentity_t *G_DropBomb(gentity_t *parent, Weapon weapon, vec3_t &start, vec3_t &dir, const vec3_t &velocity,
                      gentity_t *target, const vec3_t *targetOffset);
statValue_t GScr_GetXPScaled(ClientNum_t clientNum, statValue_t addValue);
void GScr_AddRankXPToPlayerEnt(gentity_t *playerEnt, ClientNum_t clientNum, statValue_t addValue);
extern const dvar_t *leagueWinnerBonus;
extern const dvar_t *leagueLoserBonus;

enum
{
	// where each kind of name starts among the config strings, and how many of it there can be; descriptive names, as
	// g_script_args_store.h's
	CS_LOCATION_SELECTORS = 0x427,
	MAX_LOCATION_SELECTORS = 15,
	CS_MENUS = 0x80A,
	MAX_MENUS = 32,
	CS_STATUS_ICONS = 0xA2A,
	MAX_STATUS_ICONS = 8,
	CS_HEAD_ICONS = 0xA32,
	MAX_HEAD_ICONS = 15,
	CS_HINTSTRINGS = 0x188,
	MAX_HINTSTRINGS = 0x60,

	EV_EARTHQUAKE = 0x69,

	// TurretInfo.flags and the turret's networked ones
	TURRET_MICROWAVE = 0x20000,
	TURRET_TOW = 0x40000,
	TURRET_SENTRY = 0x400000,
	EF_TURRET_SENTRY = 1,
	EF_TURRET_TOW = 2,
	EF_TURRET_MICROWAVE = 0x80,
};

// 0061A250  game_mp/g_scr_main_mp.cpp:4866 (1402D6B30). Hint strings are case-sensitive.
int G_GetHintStringIndex(int *index, const char *string)
{
	char configString[1024];
	for (int i = 0; i < MAX_HINTSTRINGS; ++i)
	{
		SV_GetConfigstring(CS_HINTSTRINGS + i, configString, sizeof(configString));
		if (!configString[0])
			SV_SetConfigstring(CS_HINTSTRINGS + i, string);
		else if (strcmp(string, configString))
			continue;
		*index = i;
		return 1;
	}
	*index = -1;
	return 0;
}

// What the four commands below share (name made up): argument 0 goes into the first free configstring of its kind,
// unless it is in one already. With none free the string goes into the first of the next kind (the server's too), but
// an error in a script ends the command first.
static void PrecacheConfigstring(int first, int max, const char *tooMany)
{
	char configString[1024];
	const char *name = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	for (int i = 0; i < max; ++i)
	{
		SV_GetConfigstring(first + i, configString, sizeof(configString));
		if (!I_stricmp(configString, name))
			return;
	}
	int i;
	for (i = 0; i < max; ++i)
	{
		SV_GetConfigstring(first + i, configString, sizeof(configString));
		if (!configString[0])
			break;
	}
	if (i == max)
		SCR_ERROR(va(tooMany, i));
	SV_SetConfigstring(first + i, name);
}

// 0061BD20  game_mp/g_scr_main_mp.cpp:6326 (1402D9920)
void GScr_PrecacheMenu()
{
	PrecacheConfigstring(CS_MENUS, MAX_MENUS, "Too many menus precached. Max allowed menus is %i");
}

// 0061BEB0  game_mp/g_scr_main_mp.cpp:6392 (1402D9D10)
void GScr_PrecacheStatusIcon()
{
	PrecacheConfigstring(CS_STATUS_ICONS, MAX_STATUS_ICONS, "Too many player status icons precached. Max allowed is %i");
}

// 0061C050  game_mp/g_scr_main_mp.cpp:6461 (1402D9F70)
void GScr_PrecacheHeadIcon()
{
	PrecacheConfigstring(CS_HEAD_ICONS, MAX_HEAD_ICONS, "Too many player head icons precached. Max allowed is %i");
}

// 0061CF90  game_mp/g_scr_main_mp.cpp:7319 (1402DBDA0)
void GScr_PrecacheLocationSelector()
{
	PrecacheConfigstring(CS_LOCATION_SELECTORS, MAX_LOCATION_SELECTORS,
	                     "Too many location selectors precached. Max allowed is %i");
}

// 0062F9F0  game_mp/g_scr_main_mp.cpp:5031 (1402D7100)
void GScr_SetReviveHintString(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (ent->classname != scr_const.trigger_use && ent->classname != scr_const.trigger_use_touch &&
	    ent->classname != scr_const.trigger_radius && ent->classname != scr_const.trigger_box)
		SCR_ERROR("The setHintString command only works on trigger_use, trigger_radius, trigger_box or "
		          "trigger_use_touch entities.\n");
	if (Scr_GetType(SCRIPTINSTANCE_SERVER, 0) == VAR_STRING && !I_stricmp(Scr_GetString(SCRIPTINSTANCE_SERVER, 0), ""))
	{
		ent->s.scale = 0xFF;
		return;
	}
	if (ent->classname == scr_const.trigger_radius || ent->classname == scr_const.trigger_box)
	{
		ent->team = 0;
		if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) > 1)
			ent->team = static_cast<unsigned char>(Scr_GetTeam(SCRIPTINSTANCE_SERVER, 1));
	}
	char hint[1024];
	Scr_ConstructMessageString(0, 0, "Hint String", hint, sizeof(hint));
	int index;
	if (!G_GetHintStringIndex(&index, hint))
		SCR_ERROR(va("Too many different hintstring values. Max allowed is %i different strings", MAX_HINTSTRINGS));
	ent->s.scale = static_cast<unsigned char>(index);
}

// 006272D0  game_mp/g_scr_main_mp.cpp:14761 (1402EBD20): an entity without a turret isn't checked for
void GScr_SetTurretType(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	const char *type = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	ent->pTurretInfo->flags &= ~TURRET_MICROWAVE;
	ent->pTurretInfo->flags &= ~TURRET_TOW;
	ent->pTurretInfo->flags &= ~TURRET_SENTRY;
	ent->s.lerp.u.turret.flags &= ~(EF_TURRET_SENTRY | EF_TURRET_TOW);
	if (!I_stricmp(type, "sentry"))
	{
		ent->pTurretInfo->flags |= TURRET_SENTRY;
		ent->s.lerp.u.turret.flags |= EF_TURRET_SENTRY;
	}
	else if (!I_stricmp(type, "tow"))
	{
		ent->pTurretInfo->flags |= TURRET_TOW;
		ent->s.lerp.u.turret.flags |= EF_TURRET_TOW;
	}
	else if (!I_stricmp(type, "microwave"))
	{
		ent->pTurretInfo->flags |= TURRET_MICROWAVE;
		ent->s.lerp.u.turret.flags |= EF_TURRET_MICROWAVE;
	}
	else
		SCR_ERROR(va("%s, Unknown turret type.", type));
}

// 00622400  game_mp/g_scr_main_mp.cpp:10400 (1402E3680)
void GScr_Earthquake()
{
	const float scale = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0);
	const int duration = RoundHalfUp(Scr_GetFloat(SCRIPTINSTANCE_SERVER, 1) * 1000.0f);
	vec3_t source;
	Scr_GetVector(SCRIPTINSTANCE_SERVER, 2, source);
	const float radius = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 3);
	if (!(scale > 0.0f))
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, "Scale must be greater than 0");
	if (duration <= 0)
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 1, "duration must be greater than 0");
	if (!(radius > 0.0f))
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 3, "Radius must be greater than 0");
	gentity_t *except = Scr_GetNumParam(SCRIPTINSTANCE_SERVER) > 4 ? Scr_GetEntity(4) : nullptr;
	gentity_t *ent = G_TempEntity(source, EV_EARTHQUAKE);
	ent->s.lerp.u.earthquake.scale = scale;
	ent->s.lerp.u.earthquake.radius = radius;
	ent->s.lerp.u.earthquake.duration = duration;
	if (except && except->client)
	{
		const int clientNum = except->client->ps.clientNum;
		ent->s.clientMask[0] = -1;
		ent->s.clientMask[clientNum >> 5] &= ~(1 << (clientNum & 31));
	}
}

// 006237B0  game_mp/g_scr_main_mp.cpp:11164 (1402E5400)
void GScr_SetBombTimer()
{
	const char *name = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	const int time = Scr_GetInt(SCRIPTINSTANCE_SERVER, 1);
	if (!I_stricmp("A", name) || !I_stricmp("primary", name))
		level.bombTimer[0] = time;
	else if (!I_stricmp("B", name) || !I_stricmp("secondary", name))
		level.bombTimer[1] = time;
	else
		SCR_ERROR(va("GScr_SetBombTimer: Unknown bomb timer name %s", name));
}

// 00623FC0  game_mp/g_scr_main_mp.cpp:11762 (1402E6AE0): the clients are told to expect the result; the server also
// hashes and logs the league values it kept
void GScr_RecordLeagueWinner()
{
	enum { LEAGUE_WINNER = 1, LEAGUE_LOSER = 2, LEAGUE_DRAW = 5 };  // descriptive: what the '_' command tells the client
	if (!Com_GameMode_IsMode(GAMEMODE_LEAGUE_MATCH))
		return;
	int winningTeam = 0;
	const unsigned int team = Scr_GetConstString(SCRIPTINSTANCE_SERVER, 0);
	if (team == scr_const.allies)
		winningTeam = 1;
	else if (team == scr_const.axis)
		winningTeam = 2;
	for (int i = 0; i < MAX_CLIENTS; ++i)
	{
		gentity_t *playerEnt = &g_entities[i];
		const ClientNum_t clientNum = static_cast<ClientNum_t>(i);
		if (!playerEnt->client || playerEnt->client->connected != CON_CONNECTED || SV_IsTestClient(i))
			continue;
		const int winnerBonus = Dvar_GetInt(leagueWinnerBonus);
		const int loserBonus = Dvar_GetInt(leagueLoserBonus);
		int result;
		statValue_t bonus;  // only its integer is set
		if (!winningTeam)
		{
			result = LEAGUE_DRAW;
			bonus.integer = (loserBonus + winnerBonus) / 2;
		}
		else if (winningTeam == playerEnt->client->team)
		{
			result = LEAGUE_WINNER;
			bonus.integer = winnerBonus;
		}
		else
		{
			result = LEAGUE_LOSER;
			bonus.integer = loserBonus;
		}
		SV_GameSendServerCommand(clientNum, SV_CMD_RELIABLE, va("%c \"%i\" %i", '_', result, 0));
		GScr_AddRankXPToPlayerEnt(playerEnt, clientNum, GScr_GetXPScaled(clientNum, bonus));
	}
}

// 006269E0  game_mp/g_scr_main_mp.cpp:14177 (1402EAD80)
void GScr_LaunchBomb(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (!ent->client)
		SCR_ERROR("LaunchBomb: entity must be a player entity");
	const char *weaponName = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	const Weapon weapon = G_GetWeaponForName(weaponName);
	if (isWeaponNone(weapon))
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0,
		               *weaponName ? va("Invalid weapon name %s", weaponName) : "Invalid weapon name");
	const weapType_t type = BG_GetWeaponDef(weapon)->weapType;
	if (type != WEAPTYPE_BULLET && type != WEAPTYPE_PROJECTILE && type != WEAPTYPE_BOMB && type != WEAPTYPE_GAS)
		SCR_ERROR(va("LaunchBomb only support bullet, bomb, gas and projectile weapons\n"));
	vec3_t muzzleTrace;
	vec3_t velocity;
	Scr_GetVector(SCRIPTINSTANCE_SERVER, 1, muzzleTrace);
	Scr_GetVector(SCRIPTINSTANCE_SERVER, 2, velocity);
	const vec3_t targetOffset = {{0.0f, 0.0f, 0.0f}};
	float length = __builtin_sqrtf(velocity.x * velocity.x + velocity.y * velocity.y + velocity.z * velocity.z);
	if (!(length > -0.0f))
		length = 1.0f;
	const float scale = 1.0f / length;
	vec3_t dir = {{velocity.x * scale, velocity.y * scale, velocity.z * scale}};
	Scr_AddEntity(G_DropBomb(ent, weapon, muzzleTrace, dir, velocity, nullptr, &targetOffset));
}
#endif
