// game/g_scr_main.cpp, Store build: script commands every game mode shares, and the entity checks they start with.
// Each comment gives the server's address and the Store MP's.
#define T6_SOURCE "game/g_scr_main.cpp"
#ifdef T6_STORE
#include "game/g_script.h"

bool Con_OpenChannel(const char *name, bool allowScript);
// name made up: "entinfo", "animscript" or "codestate" to the script debugger's channel, -1 for another name
int Com_DevhostSystemForName(const char *name);
void VEH_UnlinkPlayer(gentity_t *ent, int useExitTag, const char *reason);
// name made up: G_EntUnlink's body, which the Store calls for an entity that is linked to one
void G_EntUnlinkInternal(gentity_t *ent, bool keepParent);
extern const char *store_entityTypeNames[];  // name made up: G_GetEntityTypeName's table

// 0060BF90  game/g_scr_main.cpp:9433 (1402C9460)
gentity_t *GetEntity(scr_entref_t entref)
{
	if (entref.classnum)
	{
		Scr_ObjectError(SCRIPTINSTANCE_SERVER, "not an entity");
		return nullptr;
	}
	return &g_entities[entref.entnum];
}

// 0060C610  game/g_scr_main.cpp:9672 (1402C9B40)
gentity_t *GScr_SetupLightEntity(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (ent->s.eType != ET_LIGHT)
	{
		SCR_ERROR(va("Function can only be called on a 'light' entity; actual classname is '%s'\n",
		             SL_ConvertToString(ent->classname)));
	}
	return ent;
}

// (1402BAB80)
void GScr_Throw()
{
	SCR_ERROR("Forced script exception.");
}

// (1402BABB0)
void GScr_CreatePrintChannel()
{
	if (!Con_OpenChannel(Scr_GetString(SCRIPTINSTANCE_SERVER, 0), true))
		SCR_ERROR("Unable to create new channel.  Maximum number of channels exeeded.");
}

// (1402C6180)
void Scr_SoundFade()
{
	float volume = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0);
	int fadeTime = 0;
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) > 1)
		fadeTime = static_cast<int>(Scr_GetFloat(SCRIPTINSTANCE_SERVER, 1) * 1000.0f);
	SV_SendServerCommand(nullptr, SV_CMD_RELIABLE, "%s", va("%c %f %i\n", 'b', volume, fadeTime));
}

// (1402C75B0)
void GScr_IsEMPJammed(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (!ent->client)
		SCR_ERROR("IsEMPJammed: Entity must be a player entity");
	Scr_AddBool(SCRIPTINSTANCE_SERVER, ent->client->ps.otherFlags >> 6 & 1);
}

// (1402C7700): one bit a team, "all" for every one of them. The server passes the first argument to look at; the Store
// compiled it for 0
int Scr_GetTeamFlags(unsigned int)
{
	int flags = 0;
	for (unsigned int i = 0; i < Scr_GetNumParam(SCRIPTINSTANCE_SERVER); ++i)
	{
		if (Scr_GetConstString(SCRIPTINSTANCE_SERVER, i) == scr_const.all)
			flags |= 0x1FE;
		else
			flags |= 1 << (Scr_GetTeam(SCRIPTINSTANCE_SERVER, i) & 31);
	}
	return flags;
}

// (1402CA3C0)
void GScr_SetSpawnerTeam(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (ent->s.eType != ET_ACTOR_SPAWNER)
		SCR_ERROR("setspawnerteam can only be applied to AI spawners");
	int team = Scr_GetTeam(SCRIPTINSTANCE_SERVER, 0);
	ent->spawnerTeam = team;
}

// 0060D140  game/g_scr_main.cpp:10186 (1402CA690)
void ScrCmd_Unlink(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (ent->client && ent->client->ps.eFlags & 0x4000)
		VEH_UnlinkPlayer(ent, 0, "ScrCmd_Unlink");
	else if (ent->tagInfo)
		G_EntUnlinkInternal(ent, false);
	if (ent->client)
	{
		ent->client->linkAnglesFrac = 0.0f;
		ent->client->flags &= ~4;
		ent->client->ps.linkFlags &= ~1;
	}
}

// 0060EBF0  game/g_scr_main.cpp:11339 (1402CC7C0)
void GScr_SetTurretSpinning(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	int spinning = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	if (!ent->pTurretInfo && !ent->vehicle)
	{
		SCR_ERROR(va("entity type '%s' is not a turret or vehicle", SL_ConvertToString(ent->classname)));
		return;
	}
	if (spinning)
		ent->s.lerp.eFlags2 |= 0x400000;
	else
		ent->s.lerp.eFlags2 &= ~0x400000;
}

// 0060EF50  game/g_scr_main.cpp:11467 (1402CCB90)
void GScr_SetCharacterIndex(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	int index = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	if (ent->s.eType == ET_SCRIPTMOVER)
	{
		ent->s.lerp.u.scriptMover.aiType |= static_cast<unsigned short>(index << 8);
		return;
	}
	if (ent->s.eType != ET_ACTOR)
	{
		SCR_ERROR(va("SetCharacterIndex called on incompatible entity type %s\n",
		             store_entityTypeNames[ent->s.eType]));
		return;
	}
	ent->s.lerp.u.actor.aiType |= static_cast<unsigned short>(index << 8);
}

// 0060EFF0  game/g_scr_main.cpp:11499 (1402CCC10)
void GScr_UsePlayerFootstepTable(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (ent->s.eType != ET_SCRIPTMOVER)
	{
		SCR_ERROR(va("UsePlayerFootstepTable called on incompatible entity type %s\n",
		             store_entityTypeNames[ent->s.eType]));
		return;
	}
	ent->s.lerp.u.scriptMover.aiType |= 0x900;
}

// (1402C9AD0): the server sends the values to the script debugger; the game only checks the channel
void ScrCmd_SendAIScriptVals(scr_entref_t entref)
{
	GetEntity(entref);
	const char *channel = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	Scr_GetConstString(SCRIPTINSTANCE_SERVER, 1);
	if (Com_DevhostSystemForName(channel) == -1)
		Com_ScriptError("Invalid channel %s given to SendAIScriptVals\n", channel);
}

// (1402BCBC0)
void GScr_SendAIScriptKeys()
{
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) != 2)
		Com_ScriptError("Invalid number of arguments for SendAIScriptKeys\n");
	const char *channel = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	Scr_GetConstString(SCRIPTINSTANCE_SERVER, 1);
	if (Com_DevhostSystemForName(channel) == -1)
		Com_ScriptError("Invalid channel %s given to SendAIScriptKeys\n", channel);
}

// (1402BB5F0): nothing is posted in the game
void GScr_BBPostDemoStreamStatsForRound()
{
	bool isInt = false;
	if (!Scr_GetNumParam(SCRIPTINSTANCE_SERVER))
		SCR_ERROR(va("parameter %d does not exist", 1));
	else
		isInt = gScrVmPub[SCRIPTINSTANCE_SERVER].top->type == VAR_INTEGER;
	if (!isInt)
	{
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0,
		               "GScr_BBPostDemoStreamStatsForRound: Invalid round number, must be an integer");
	}
	Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
}

// The fields scripts can read but not set: one function a kind of object, named by the field's table entry
struct ScriptFieldName
{
	const char *name;
};
struct vehicle_fields_s : ScriptFieldName {};
struct client_fields_s : ScriptFieldName {};
struct actor_fields_s : ScriptFieldName {};
struct sentient_fields_s : ScriptFieldName {};

// (1402F8EF0)  game_mp/g_spawn_mp.cpp
void Scr_ReadOnlyField(gentity_t *, int)
{
	SCR_ERROR("Tried to set a read only entity field");
}
// (14025D100)  game/vehicle_fields.cpp
void VehicleScr_ReadOnly(gentity_t *, const vehicle_fields_s *field)
{
	SCR_ERROR(va("vehicle field %s is read-only", field->name));
}
// (14026A4F0)  game/g_client_fields.cpp
void ClientScr_ReadOnly(gclient_t *, const client_fields_s *field)
{
	SCR_ERROR(va("player field %s is read-only", field->name));
}
// (140534F20)  game/actor_fields.cpp
void ActorScr_ReadOnly(actor_t *, const actor_fields_s *field)
{
	SCR_ERROR(va("actor field %s is read-only", field->name));
}
// (140559F50)  game/sentient_fields.cpp
void SentientScr_ReadOnly(sentient_t *, const sentient_fields_s *field)
{
	SCR_ERROR(va("sentient property '%s' is read-only", field->name));
}
// (14026B490)  game/g_client_fields.cpp
void ClientScr_SetForceSpectatorClient(gclient_t *client, const client_fields_s *)
{
	int clientNum = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	if (clientNum < -1 || clientNum >= 18)
		SCR_ERROR("spectatorclient can only be set to -1, or a valid client number");
	client->forceSpectatorClient = clientNum;
}

// game/g_hudelem.cpp: hud elements scripts create
struct game_hudelem_s
{
	unsigned char unknown0[0x88];
};
extern game_hudelem_s g_hudelems[];
// (1402918B0)
game_hudelem_s *HECmd_GetHudElem(scr_entref_t entref)
{
	if (entref.classnum == 1)
		return &g_hudelems[entref.entnum];
	Scr_ObjectError(SCRIPTINSTANCE_SERVER, "not a hud element");
	return nullptr;
}

// game/g_missile.cpp: what draws missiles in or pushes them away
struct Attractor_t
{
	bool inUse;
	bool isAttractor;
	int entnum;
	vec3_t origin;
	float strength;
	float maxDist;
};
static_assert(sizeof(Attractor_t) == 0x1C, "Attractor_t");
extern Attractor_t attrGlob[32];

// 005F28D0  game/g_missile.cpp:2807 (1402A99A0)
void Scr_MissileDeleteAttractor()
{
	unsigned int index = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	if (index >= 32)
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, "Invalid attractor or repulsor");
	__builtin_memset(&attrGlob[index], 0, sizeof(Attractor_t));
}

// (1402A94D0)
unsigned int Missile_GetFreeAttractor()
{
	for (int i = 0; i < 32; ++i)
	{
		if (!attrGlob[i].inUse)
			return i;
	}
	SCR_ERROR(va("Ran out of attractor/repulsors.  Max allowed: %i", 32));
	return 32;
}

// 006729B0  game/g_weapon.cpp:3012 (140335EB0)
void G_SelectWeapon(ClientNum_t clientNum, Weapon weapon)
{
	SV_GameSendServerCommand(clientNum, SV_CMD_RELIABLE, va("%c %i", 'h', weapon.weaponData));
	if (SV_IsTestClient(clientNum))
		level.bots[clientNum].weapon = weapon.weaponData;
}
#endif
