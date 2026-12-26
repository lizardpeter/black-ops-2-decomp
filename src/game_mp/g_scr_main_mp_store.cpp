// game_mp/g_scr_main_mp.cpp, Store build: multiplayer's script commands. Each comment gives the server's address and
// the Store MP's.
#define T6_SOURCE "game_mp/g_scr_main_mp.cpp"
#ifdef T6_STORE
#include "game/g_scr_main_store.h"
#include "game/g_script.h"

int G_ModelIndex(const char *name);
int G_MaterialIndex(const char *name);
int G_LocalizedStringIndex(const char *string);
int G_RumbleIndex(const char *name);
Weapon BG_GetWeaponForFullName(const char *name, Weapon (*lookup)(const char *));
Weapon G_GetWeaponForName_Internal(const char *name);
gentity_t *SV_AddTestClient();
int GScr_UpdateTagInternal(gentity_t *ent, unsigned int tagName, cached_tag_mat_t *cachedTag);
void AxisToAngles(const vec3_t *const axis, vec3_t &angles);
void Sentient_GetEyePosition(const sentient_t *self, vec3_t &eyePosition);
int LiveTracker_WriteByName(const char *colName, unsigned __int64 xuid, int value);
team_t VEH_GetOccupantsTeam(gentity_t *ent);
void Path_ConnectPathsForEntity(gentity_t *ent);
void Cbuf_AddText(LocalClientNum_t localClientNum, const char *text);

// name made up: g_serverSession's players, from their xuid on
struct ServerSessionUser
{
	unsigned __int64 xuid;
	unsigned char unknown8[0x48 - 8];
};
extern ServerSessionUser store_serverSessionUsers[];

// 00616200 (1402D1D40)
void GScr_PrecacheTurret()
{
	if (!level.initializing)
		SCR_ERROR("precacheTurret must be called before any wait statements in the level script\n");
	BG_GetWeaponForFullName(Scr_GetString(SCRIPTINSTANCE_SERVER, 0), G_GetWeaponForName_Internal);
}

// 00616670 (1402D2170)
void ScrCmd_ReportUser(scr_entref_t entref)
{
	int clientNum = GetPlayerEntity(entref)->s.number;
	int value = Scr_GetInt(SCRIPTINSTANCE_SERVER, 1);
	unsigned __int64 xuid = store_serverSessionUsers[clientNum].xuid;
	LiveTracker_WriteByName(Scr_GetString(SCRIPTINSTANCE_SERVER, 0), xuid, value);
}

// 00616740 (1402D21E0)
void ScrCmd_SetMoveSpeedScale(scr_entref_t entref)
{
	gentity_t *ent = GetPlayerEntity(entref);
	float scale = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0);
	ent->client->moveSpeedScaleMultiplier = scale;
}

// 006170C0 (1402D2C50)
void ScrCmd_GetEye(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (!ent->sentient)
	{
		SCR_ERROR(va("getEye must be called on an AI or player, not on a '%s'", SL_ConvertToString(ent->classname)));
	}
	vec3_t eyePosition;
	Sentient_GetEyePosition(ent->sentient, eyePosition);
	Scr_AddVector(SCRIPTINSTANCE_SERVER, eyePosition);
}

// 00619E00 (1402D63D0)
void GScr_ConnectPaths(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (!(ent->flags & 0x800))  // Path_IsDynamicBlockingEntity
	{
		if (ent->classname == scr_const.script_brushmodel)
			SCR_ERROR("script_brushmodel must have DYNAMICPATH set to connect paths");
		SCR_ERROR(va("entity of type '%s' cannot connect paths \n\n", SL_ConvertToString(ent->classname)));
	}
	Path_ConnectPathsForEntity(ent);
}

// 0061A020 (1402D67C0)
void Scr_SetStableMissile(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	int stable = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	if (ent->s.eType != ET_PLAYER)
		SCR_ERROR("Type should be a player");
	if (stable)
		ent->flags |= 0x20000;
	else
		ent->flags &= ~0x20000;
}

// 0062F960 (1402D7040): the field of view goes out in the hardline team byte
void GScr_SetFOVForKillcam(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (ent->s.eType != ET_SCRIPTMOVER)
		SCR_ERROR("The SetFOVForKillcam command only works on script mover entities.\n");
	int fov = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	if (fov < 0 || fov > 120)
		SCR_ERROR("The SetFOVForKillcam fov valid range is [0,120].\n");
	ent->s.hardlineTeam = static_cast<unsigned char>(fov);
}

// 0061A5B0 (1402D7300)
void GScr_UseTriggerRequireLookAt(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (ent->classname != scr_const.trigger_use && ent->classname != scr_const.trigger_radius_use &&
	    ent->classname != scr_const.trigger_box && ent->handler != 0x16)
	{
		SCR_ERROR("The UseTriggerRequireLookAt command only works on trigger_use entities.\n");
	}
	ent->trigger.requireLookAt = true;
}

// 0061E240 (1402DDCE0)
void GScr_SetWorldFogActiveBank(scr_entref_t entref)
{
	int clientNum = -1;
	int bank = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	gentity_t *ent = GetEntity(entref);
	if (ent && ent->r.inuse && ent->client)
		clientNum = ent->s.number;
	else
		SCR_ERROR("setworldfogactivebank() called on an invalid client entity.\n");
	SV_GameSendServerCommand(static_cast<ClientNum_t>(clientNum), SV_CMD_RELIABLE, va("%c %i", 'r', bank));
}

// 0061EB20 (1402DEB90)
void Scr_PrecacheModel()
{
	if (!level.initializing)
		SCR_ERROR("precacheModel must be called before any wait statements in the gametype or level script\n");
	const char *name = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	if (!*name)
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, "Model name string is empty");
	G_ModelIndex(name);
}

// 0061EB60 (1402DEDE0)
void Scr_PrecacheShader()
{
	if (!level.initializing)
		SCR_ERROR("precacheShader must be called before any wait statements in the gametype or level script\n");
	const char *name = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	if (!*name)
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, "Shader name string is empty");
	G_MaterialIndex(name);
}

// 0061EBB0 (1402DEE70)
void Scr_PrecacheString()
{
	if (!level.initializing)
		SCR_ERROR("precacheString must be called before any wait statements in the gametype or level script\n");
	const char *string = Scr_GetIString(SCRIPTINSTANCE_SERVER, 0);
	if (*string)
		G_LocalizedStringIndex(string);
}

// 0061EBF0 (1402DEED0)
void Scr_PrecacheRumble()
{
	if (!level.initializing)
		SCR_ERROR("precacheRumble must be called before any wait statements in the level script\n");
	G_RumbleIndex(Scr_GetString(SCRIPTINSTANCE_SERVER, 0));
}

// 00620E20 (1402E19E0)
void Scr_PredictSpawnPoint(scr_entref_t entref)
{
	int clientNum = GetEntity(entref)->s.number;
	vec3_t origin;
	vec3_t angles;
	Scr_GetVector(SCRIPTINSTANCE_SERVER, 0, origin);
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) > 1)
		Scr_GetVector(SCRIPTINSTANCE_SERVER, 1, angles);  // read, then not sent
	SV_GameSendServerCommand(static_cast<ClientNum_t>(clientNum), SV_CMD_CAN_IGNORE,
	                         va("%c %i %i %i", 'c', static_cast<int>(origin.x), static_cast<int>(origin.y),
	                            static_cast<int>(origin.z)));
}

// 006220D0 (1402E3190)
void GScr_SetTeamScore()
{
	int team = Scr_GetTeam(SCRIPTINSTANCE_SERVER, 0);
	int score = Scr_GetInt(SCRIPTINSTANCE_SERVER, 1);
	level.teamScores[team] = score;
	SV_SendServerCommand(nullptr, SV_CMD_CAN_IGNORE, "%s", va("%c %i %i", 'i', team, score));
	level.bUpdateScoresForIntermission = 1;
}

// 00622150 (1402E3230)
void GScr_SetClientNameMode()
{
	unsigned short mode = Scr_GetConstString(SCRIPTINSTANCE_SERVER, 0);
	if (mode == scr_const.auto_change)
		level.manualNameChange = 0;
	else if (mode == scr_const.manual_change)
		level.manualNameChange = 1;
	else
		SCR_ERROR("Unknown mode");
}

// 006229B0 (1402E3F60)
void GScr_GetTagOrigin(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	unsigned int tagName = Scr_GetConstLowercaseString(SCRIPTINSTANCE_SERVER, 0);
	GScr_UpdateTagInternal(ent, tagName, &level.cachedTagMat);
	Scr_AddVector(SCRIPTINSTANCE_SERVER, level.cachedTagMat.tagMat[3]);
}

// 006229F0 (1402E3FA0)
void GScr_GetTagAngles(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	unsigned int tagName = Scr_GetConstLowercaseString(SCRIPTINSTANCE_SERVER, 0);
	GScr_UpdateTagInternal(ent, tagName, &level.cachedTagMat);
	vec3_t angles;
	AxisToAngles(level.cachedTagMat.tagMat, angles);
	Scr_AddVector(SCRIPTINSTANCE_SERVER, angles);
}

// name made up: the check GScr_MapRestart and GScr_MissionFailed share
static void CheckLevelRunning()
{
	if (level.finished)
	{
		SCR_ERROR(level.finished == 1 ? "map_restart already called" : "exitlevel already called");
	}
	level.finished = 1;
}

// 00623540 (1402E50C0)
void GScr_MapRestart()
{
	CheckLevelRunning();
	level.savepersist = 0;
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER))
		level.savepersist = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	Cbuf_AddText(Com_LocalClients_GetPrimary(), "fast_restart\n");
}

// 006235B0 (1402E5140)
void GScr_MissionFailed()
{
	CheckLevelRunning();
	Cbuf_AddText(Com_LocalClients_GetPrimary(), "map_restart\n");
}

// 00623730 (1402E5390)
void GScr_AddTestClient()
{
	if (gentity_t *ent = SV_AddTestClient())
	{
		Scr_AddObject(SCRIPTINSTANCE_SERVER,
		              Scr_GetEntityId(SCRIPTINSTANCE_SERVER, ent->s.number, 0, Com_LocalClients_GetPrimary()));
	}
}

// 00623D60 (1402E6780)
void GScr_BanPlayer()
{
	Cbuf_AddText(Com_LocalClients_GetPrimary(), va("banClient %i\n", Scr_GetInt(SCRIPTINSTANCE_SERVER, 0)));
}

// 00625E40 (1402E9D60)
void GScr_isTestClient(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (!ent->client)
		SCR_ERROR("istestclient: entity must be a player entity");
	Scr_AddBool(SCRIPTINSTANCE_SERVER, SV_IsTestClient(ent->s.number));
}

// 00626B80 (1402EAFB0)
void GScr_MakeGrenadeDud(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (ent->s.eType != ET_MISSILE)
	{
		SCR_ERROR("MakeGrenadeDud: entity must be a grenade entity");
		return;
	}
	ent->s.lerp.u.missile.forcedDud = 1;
}

// 00630740 (1402EBF70)
void GScr_SetTeam(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (ent->s.eType == ET_PLAYER || ent->s.eType == ET_ACTOR)
		SCR_ERROR("SetTeam can not be used for players or actors");
	int team = Scr_GetTeam(SCRIPTINSTANCE_SERVER, 0);
	ent->s.lerp.teamAndOwnerIndex &= ~0xF;
	ent->s.lerp.teamAndOwnerIndex |= static_cast<short>(team);
}

// 006273E0 (1402EBFD0)
void GScr_GetTeam(scr_entref_t entref)
{
	int team = 0;
	gentity_t *ent = GetEntity(entref);
	switch (ent->s.eType)
	{
	case ET_PLAYER:
		team = ent->client->team;
		break;
	case ET_MISSILE:
		team = ent->missile.team;
		break;
	case ET_VEHICLE:
		team = VEH_GetOccupantsTeam(ent);
		break;
	case ET_ACTOR:
		team = ent->sentient->eTeam;
		break;
	}
	Scr_AddTeam(SCRIPTINSTANCE_SERVER, team);
}

// game_mp/spawnsystem_mp.cpp: the influences on where players spawn (0x90 bytes each)
struct SpawnInfluencer
{
	bool inUse;
	bool enabled;
	unsigned char unknown2[0x14 - 2];
	int teamMask;
	unsigned char unknown18[0x90 - 0x18];
};
static_assert(sizeof(SpawnInfluencer) == 0x90, "SpawnInfluencer");
extern SpawnInfluencer store_spawnInfluencers[];  // name made up
// name made up: takes a removed influencer off the list the spawn system walks
void SpawnSystem_RemoveInfluencerFromList(SpawnInfluencer *influencer);

// 006287D0 (1402EDF80)
void GScr_RemoveInfluencer()
{
	SpawnInfluencer *influencer = &store_spawnInfluencers[Scr_GetInt(SCRIPTINSTANCE_SERVER, 0)];
	if (influencer->inUse)
	{
		influencer->inUse = false;
		SpawnSystem_RemoveInfluencerFromList(influencer);
	}
	else
	{
		SCR_ERROR("Trying to remove influencer that does not exist\n");
	}
}

// 00628800 (1402EDFE0)
void GScr_EnableInfluencer()
{
	SpawnInfluencer *influencer = &store_spawnInfluencers[Scr_GetInt(SCRIPTINSTANCE_SERVER, 0)];
	int enabled = Scr_GetInt(SCRIPTINSTANCE_SERVER, 1);
	if (influencer->inUse)
		influencer->enabled = enabled != 0;
	else
		SCR_ERROR("Trying to enable influencer that does not exist\n");
}

// 00628840 (1402EE050)
void GScr_SetInfluencerTeamMask()
{
	SpawnInfluencer *influencer = &store_spawnInfluencers[Scr_GetInt(SCRIPTINSTANCE_SERVER, 0)];
	int teamMask = Scr_GetInt(SCRIPTINSTANCE_SERVER, 1);
	if (influencer->inUse)
		influencer->teamMask = teamMask;
	else
		SCR_ERROR("Trying to set influencer team mask on an influencer that does not exist\n");
}

// 0062B680 (1402F2280)
void GScr_ClearClientFlag(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	unsigned int index = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	if (index > 15)
	{
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0,
		               va("ClearClientFlag: Index %i out of range (0 - %i)\n", index, 15));
		return;
	}
	if (ent->client)
		ent->client->ps.eFlags2 &= ~(1 << (index & 31));
	else
		ent->s.lerp.eFlags2 &= ~(1 << (index & 31));
}

// 0062BC00 (1402F2830)
void GScr_IsSprinting(scr_entref_t entref)
{
	gclient_t *client = GetEntity(entref)->client;
	if (!client)
	{
		SCR_ERROR("IsSprinting can only be called on a player.");
		return;
	}
	// PM_IsSprinting
	int sprinting = client->ps.lastSprintStart && client->ps.lastSprintStart > client->ps.lastSprintEnd;
	Scr_AddInt(SCRIPTINSTANCE_SERVER, sprinting);
}

// 006045D0  game_mp/g_scr_helicopter.cpp:405 (1402BAA00)
void Scr_Vehicle_Think(gentity_t *ent);
void Helicopter_Think(gentity_t *ent)
{
	Scr_Vehicle_Think(ent);
	ent->nextthink = level.time + 50;
}
// 0062E340  game_mp/g_scr_main_mp.cpp:20662 (1402F5810)
void GScr_AddEntity(gentity_t *pEnt)
{
	if (pEnt)
		Scr_AddEntity(pEnt);
	else
		Scr_AddUndefined(SCRIPTINSTANCE_SERVER);
}

// 006236A0  game_mp/g_scr_main_mp.cpp:11034 (1402E5270, with game/g_main_common.cpp's ExitLevel inlined): the argument says
// whether the scripts' persistent data stays
void SV_MatchEnd();
void G_LogPrintf(const char *fmt, ...);
void GScr_ExitLevel()
{
	if (level.finished)
		SCR_ERROR(level.finished == 1 ? "map_restart already called" : "exitlevel already called");
	level.finished = 3;
	level.savepersist = 0;
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER))
		level.savepersist = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	SV_MatchEnd();
	for (int i = 0; i < level.maxclients; ++i)
	{
		if (level.clients[i].connected == CON_CONNECTED)
			level.clients[i].connected = 1;  // connecting
	}
	G_LogPrintf("ExitLevel: executed\n");
}

// 0062AE90  game_mp/g_scr_main_mp.cpp:17494 (1402F1520): which set of client fields an entity has, and its values: nothing
// for a kind without any
void GScr_GetFieldSetForEntityType(gentity_t *pEnt, int *fieldSetIndex, void **fieldData)
{
	switch (pEnt->s.eType)
	{
	case ET_PLAYER:
		break;
	case ET_PLAYER_INVISIBLE:
		if (!pEnt->client)
			return;
		break;
	case ET_MISSILE:
		*fieldSetIndex = 10;
		*fieldData = &pEnt->s.lerp;
		return;
	case ET_SCRIPTMOVER:
		*fieldSetIndex = 6;
		*fieldData = &pEnt->s.lerp;
		return;
	case ET_TURRET:
		*fieldSetIndex = 9;
		*fieldData = &pEnt->s.lerp;
		return;
	case ET_HELICOPTER:
		*fieldSetIndex = 7;
		*fieldData = &pEnt->s.lerp;
		return;
	case ET_PLANE:
		*fieldSetIndex = 8;
		*fieldData = &pEnt->s.lerp;
		return;
	case ET_VEHICLE:
		*fieldSetIndex = 2;
		*fieldData = &pEnt->s.lerp;
		return;
	case ET_ACTOR:
	case ET_ACTOR_CORPSE:
		*fieldSetIndex = 1;
		*fieldData = &pEnt->s.lerp;
		return;
	case ET_ZBARRIER:
		*fieldSetIndex = 11;
		*fieldData = &pEnt->s.lerp;
		return;
	default:
		return;
	}
	*fieldData = pEnt->client;
	*fieldSetIndex = 4;
}
#endif
