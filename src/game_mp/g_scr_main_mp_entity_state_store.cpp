// game_mp/g_scr_main_mp.cpp: script visibility, collision, state and health.
#ifdef T6_STORE
#include "game/g_scr_main_store.h"

extern const dvar_t *com_maxclients;
Weapon BG_FindWeaponForName(const char *name);
float CM_GetWaterHeight(const vec3_t &point, float top, float bottom);
static_assert(__builtin_offsetof(entityState_s, groundEntityNum) == 0xDA, "entityState_s.groundEntityNum");
static_assert(__builtin_offsetof(playerState_s, groundEntityNum) == 0xA4, "playerState_s.groundEntityNum");
static_assert(__builtin_offsetof(entityState_s, weapon) == 0xE4, "entityState_s.weapon");
static_assert(__builtin_offsetof(entityState_s, lerp.eFlags2) == 8, "LerpEntityState.eFlags2");
static_assert(__builtin_offsetof(gentity_t, maxHealth) == 0x1C8, "gentity_t.maxHealth");

// B1019: the player-specific commands take any entity number without checking it is a client slot.
static void SetPlayerVisibility(gentity_t *entity, int number, bool hidden)
{
	int &mask = entity->s.clientMask[number >> 5];
	unsigned bit = 1u << (number & 31);
	if (hidden)
		mask |= bit;
	else
		mask &= ~bit;
}

static void SetTeamVisibility(scr_entref_t entref, bool except)
{
	gentity_t *entity = GetEntity(entref);
	int team = Scr_GetTeam(SCRIPTINSTANCE_SERVER, 0);
	entity->s.clientMask[0] = -1;
	int maxClients = Dvar_GetInt(com_maxclients);
	for (int i = 0; i < maxClients; ++i)
	{
		const gentity_t &player = g_entities[i];
		if (player.r.inuse && (player.client->team == team) != except)
			SetPlayerVisibility(entity, player.s.number, false);
	}
}

static int &ClientFlags(gentity_t *entity)
{
	return entity->client ? entity->client->ps.eFlags2 : entity->s.lerp.eFlags2;
}

static int ClientFlagIndex()
{
	int index = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	// B1020: GetClientFlag reports the setter's name too.
	if (static_cast<unsigned>(index) > 15)
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, va("SetClientFlag: Index %i out of range (0 - %i)\n", index, 15));
	return index;
}

// 00616A40  g_scr_main_mp.cpp:2305 (1402D24B0)
void ScrCmd_SetVisibleToPlayer(scr_entref_t entref)
{
	gentity_t *entity = GetEntity(entref);
	SetPlayerVisibility(entity, Scr_GetEntity(0)->s.number, false);
}

// 00616AB0  g_scr_main_mp.cpp:2319 (1402D2540)
void ScrCmd_SetInvisibleToPlayer(scr_entref_t entref)
{
	gentity_t *entity = GetEntity(entref);
	int number = Scr_GetEntity(0)->s.number;
	bool hidden = Scr_GetNumParam(SCRIPTINSTANCE_SERVER) <= 1 || Scr_GetInt(SCRIPTINSTANCE_SERVER, 1);
	SetPlayerVisibility(entity, number, hidden);
}

// 00616BE0  g_scr_main_mp.cpp:2423 (1402D2680)
void ScrCmd_SetVisibleToTeam(scr_entref_t entref)
{
	SetTeamVisibility(entref, false);
}

// 00616CA0  g_scr_main_mp.cpp:2467 (1402D2750)
void ScrCmd_SetVisibleToAllExceptTeam(scr_entref_t entref)
{
	SetTeamVisibility(entref, true);
}

// 00616EA0  g_scr_main_mp.cpp:2771 (1402D2AA0)
void ScrCmd_GetLinkedEnt(scr_entref_t entref)
{
	gentity_t *entity = GetEntity(entref);
	if (entity->tagInfo)
		Scr_AddEntity(entity->tagInfo->parent);
}

// 00618690  g_scr_main_mp.cpp:3595 (1402D4710)
void ScrCmd_GetNormalHealth(scr_entref_t entref)
{
	gentity_t *entity = GetEntity(entref);
	// B1021: nonplayers return raw health. Player maxHealth is assumed to be nonzero.
	float health = static_cast<float>(entity->health);
	if (entity->client && entity->health)
		health /= static_cast<float>(entity->client->maxHealth);
	Scr_AddFloat(SCRIPTINSTANCE_SERVER, health);
}

// 00618710  g_scr_main_mp.cpp:3615 (1402D4810)
void ScrCmd_SetNormalHealth(scr_entref_t entref)
{
	gentity_t *entity = GetEntity(entref);
	float value = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0);
	float fraction = value < 1.0f ? value : 1.0f;
	int health;
	if (entity->client)
	{
		int maximum = entity->client->maxHealth;
		SV_GameSendServerCommand(static_cast<ClientNum_t>(entity - g_entities), SV_CMD_CAN_IGNORE, va("%c \"%i\"", '?', 0));
		health = RoundHalfUp(maximum * fraction);
	}
	else
	{
		// B1021: this direction uses maxHealth even for nonplayers and truncates the result.
		float scaled = entity->maxHealth ? entity->maxHealth * fraction : fraction;
		health = _mm_cvttss_si32(_mm_set_ss(scaled));
	}
	if (health > 0)
		entity->health = health;
}

// 00618F00  g_scr_main_mp.cpp:3899 (1402D51B0)
void GScr_SetCameraSpikeActive(scr_entref_t entref)
{
	gentity_t *entity = GetEntity(entref);
	if (!entity->client)
	{
		SCR_ERROR("USAGE: Must be called on a client\n");
		return;
	}
	const playerState_s &ps = entity->client->ps;
	if (BG_GetWeaponDef(ps.weapon)->guidedMissileType != 6 || ps.fWeaponPosFrac < 0.5f)
	{
		if (Scr_GetInt(SCRIPTINSTANCE_SERVER, 0))
			entity->client->ps.weapFlags |= 0x800000;
		else
			entity->client->ps.weapFlags &= ~0x800000LL;
	}
}

// 006191B0  g_scr_main_mp.cpp:4130 (1402D5580)
void ScrCmd_SetContents(scr_entref_t entref)
{
	gentity_t *entity = GetEntity(entref);
	int contents = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	Scr_AddInt(SCRIPTINSTANCE_SERVER, entity->contents);
	entity->contents = contents;
	SV_LinkEntity(entity);
}

// 00619FA0  g_scr_main_mp.cpp:4776 (1402D6750)
void ScrCmd_GetStance(scr_entref_t entref)
{
	gclient_t *client = GetEntity(entref)->client;
	if (!client)
	{
		SCR_ERROR("GetStance is only defined for players.");
		return;
	}
	int flags = client->ps.pm_flags;
	Scr_AddConstString(SCRIPTINSTANCE_SERVER, flags & 1 ? scr_const.prone : flags & 2 ? scr_const.crouch : scr_const.stand);
}

// 0061E960  g_scr_main_mp.cpp:8445 (1402DEA80)
void GScr_DepthInWater(scr_entref_t entref)
{
	gentity_t *entity = GetEntity(entref);
	float height = CM_GetWaterHeight(entity->currentOrigin, 200.0f, -200.0f);
	float depth = height - entity->currentOrigin[2];
	Scr_AddFloat(SCRIPTINSTANCE_SERVER, depth >= 0.0f ? depth : 0.0f);
}

// 00627270  g_scr_main_mp.cpp:14660 (1402EBAA0)
void GScr_SetEntityWeapon(scr_entref_t entref)
{
	gentity_t *entity = GetEntity(entref);
	const char *name = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	Weapon weapon = BG_FindWeaponForName(name);
	if (isWeaponNone(weapon))
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, va("Unknown weapon name \"%s\".\n", name));
	else
		entity->s.weapon = weapon;
}

// 0062B560  g_scr_main_mp.cpp:18329 (1402F20C0)
void GScr_SetClientFlag(scr_entref_t entref)
{
	gentity_t *entity = GetEntity(entref);
	int index = ClientFlagIndex();
	ClientFlags(entity) |= 1 << index;
}

// 0062B5F0  g_scr_main_mp.cpp:18371 (1402F2170)
void GScr_GetClientFlag(scr_entref_t entref)
{
	gentity_t *entity = GetEntity(entref);
	int index = ClientFlagIndex();
	Scr_AddBool(SCRIPTINSTANCE_SERVER, (ClientFlags(entity) & (1 << index)) != 0);
}

// 0062BAE0  g_scr_main_mp.cpp:18642 (1402F2700)
void GScr_GetGroundEnt(scr_entref_t entref)
{
	gentity_t *entity = GetEntity(entref);
	int ground = entity->client ? entity->client->ps.groundEntityNum : entity->s.groundEntityNum;
	if (ground < ENTITYNUM_NONE && g_entities[ground].r.inuse)
		Scr_AddEntity(&g_entities[ground]);
}
#endif
