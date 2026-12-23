// game_mp/g_scr_main_mp.cpp, Store build: multiplayer's script commands, second part (g_scr_main_mp_store.cpp has the
// first). Each comment gives the server's address and the Store MP's.
#define T6_SOURCE "game_mp/g_scr_main_mp.cpp"
#ifdef T6_STORE
#include "game/g_scr_main_store.h"

#include <stdlib.h>
#include <string.h>

#include "bgame/bg_animation_store.h"
#include "bgame/bg_unlockables_store.h"
#include "bgame/bg_weapons_attachment_store.h"
#include "xanim/xanim_store.h"

extern "C" unsigned __int64 _strtoui64(const char *string, char **end, int radix);

// xanim/xmodel.h: the start of a model (gfx_d3d/r_pipeline_state_store.h has all of it, with Direct3D's types)
struct XModel
{
	const char *name;
	unsigned char numBones;
	unsigned char unknown9[0x10 - 0x9];
	unsigned short *boneNames;  // script strings
};
static_assert(__builtin_offsetof(XModel, boneNames) == 0x10, "XModel.boneNames");

struct PartyData_s;
XModel *SV_XModelGet(const char *name);
unsigned int FindEntityId(scriptInstance_t inst, int entnum, unsigned int classnum, LocalClientNum_t clientNum);
void Scr_NotifyId(scriptInstance_t inst, LocalClientNum_t clientNum, unsigned int id, unsigned int stringValue,
                  unsigned int paramcount);
scr_anim_s Scr_GetAnim(scriptInstance_t inst, unsigned int index, XAnimTree_s *tree);
void XAnimClearTreeGoalWeightsInternal(XAnimTree_s *tree, unsigned int infoIndex, float blendTime, int forceBlendTime,
                                       int cmdIndex);
void Path_DisconnectPathsForEntity(gentity_t *ent);
void Bot_InvalidatePaths();
void MatchRecordEnd(gclient_t *client);
void SV_SetClientStat(ClientNum_t clientNum, ddlState_t *searchState, ddlValue_t value);
int SV_MapExists(const char *name);
int Party_GetAssignedTeam(PartyData_s *party, unsigned __int64 xuid);
int BG_LoadShellShockDvars(const char *name);
struct shellshock_parms_t;
void BG_SetShellShockParmsFromDvars(shellshock_parms_t *parms);
void ClientUserinfoChanged(ClientNum_t clientNum);
int LiveStats_GetGameTypeIndexFromRef(const char *gameTypeRef);
void Actor_SimplifyStateTransitions(actor_t *self);
void MT_FreeIndex(unsigned int nodeNum, int numBytes);
extern "C" ddlState_t s_playerStatsRootState;
extern PartyData_s g_lobbyData;
bool SpawnSystem_AddPoint(int team, gentity_t *ent);
void SpawnSystem_SortPoints();
int SpawnSystem_UpdateSpawnPointsForPlayer(gentity_t *ent, int pointTeam, int influencerTeam, int maxPoints, bool useAll);
// name made up: SpawnSystem_IsSpawnPointVisible with the crouch height as its argument
bool SpawnSystem_IsSpawnPointVisible(vec3_t &origin, vec3_t &angles, int visTeamsMask, gentity_t *ignoreEntity, bool crouch,
                                     vec3_t *start, vec3_t *end);
gentity_t *G_FireGrenade(gentity_t *parent, vec3_t &start, vec3_t &velocity, Weapon grenadeWPID, unsigned char grenModel,
                         int rotate, int time);
void G_LogPrintf(const char *fmt, ...);
bool SV_ZombieNameRandomFriend(ControllerIndex_t controllerIndex, char *buf);
gentity_t *SpawnActor(gentity_t *ent, unsigned int targetname);
void Com_SetSlowMotion(float startTimescale, float endTimescale, int deltaMsec);
int BG_GetClipSize(Weapon weapon);
float Vec3Normalize(vec3_t &v);
extern "C" char *strtok(char *string, const char *delimiters);
int G_CallSpawnEntity(gentity_t *ent);
int G_DObjGetWorldTagMatrix(const gentity_t *ent, unsigned int tagName, vec3_t *const tagMat);
void Scr_FxParamError(int paramIndex, const char *errorString, int fxId);
void Scr_SetFxAngles(int givenAxisCount, vec3_t *const axis, vec3_t &angles);
void G_ExplodeMissile(gentity_t *ent);
unsigned int BG_GetPerkIndexForName(const char *perkName);
int MatchRecord_SearchCreateForPlayer(gclient_t *client, ddlState_t *playerState);
int DDL_Lookup_MoveTo(const ddlState_t *searchState, const char *name, ddlState_t *resultState);
void Dvar_SetColor(const dvar_t *dvar, float r, float g, float b);  // opaque: the server passes an alpha of 1
void Scr_SetFog(const char *cmd, float start, float density, float heightDensity, float baseHeight, float r, float g, float b,
                float colorScale, float sunColR, float sunColG, float sunColB, float sunDirX, float sunDirY, float sunDirZ,
                float sunStartAng, float sunStopAng, float time, float maxOpacity);
const char *BG_UnlockablesGetColStringForItemIndex(int itemIndex, int column);
int BG_UnlockablesGetItemIndexFromRef(const char *itemName);
bool IsBonusCardItemActive(int clientNum, int itemIndex, int loadoutClass, int bonusCard);
CACRoot Scr_GetCACRoot(gentity_t *ent, loadoutClass_t customClass);
void GScr_GetFieldSetForEntityType(gentity_t *ent, int *fieldSet, void **data);
void Scr_ConstructMessageString(int firstParmIndex, int lastParmIndex, const char *errorContext, char *string,
                                unsigned int stringLimit);
int G_GetHintStringIndex(int *index, const char *string);
extern unsigned char bg_shellshockParms[][0x204];  // shellshock_parms_t

// 006150B0  game_mp/g_scr_main_mp.cpp:1064 (1402CFEF0)
void Scr_VerifyWeaponIndex(Weapon weapon, const char *weaponName)
{
	if (weapon.weaponIdx)
		return;
	if (!I_stricmp("none", weaponName))
	{
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, va("Weapon name \"%s\" is not valid.\n", weaponName));
		return;
	}
	Scr_ParamError(SCRIPTINSTANCE_SERVER, 0,
	               va("Unknown weapon name \"%s\": script may need to call PreCacheItem(\"%s\") during level init.\n",
	                  weaponName, weaponName));
}

// 00615F60  game_mp/g_scr_main_mp.cpp:1755 (1402D1990)
void Scr_SetWeapon(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (ent->s.eType == ET_PLAYER)
	{
		SCR_ERROR(va("Scr_SetWeapon: should not be used with players"));
		return;
	}
	const char *weaponName = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	Weapon weapon = BG_GetWeaponForFullName(weaponName, G_GetWeaponForName_Internal);
	if (!weapon.weaponData || !weapon.weaponIdx)
		SCR_ERROR(va("SetWeapon called with unknown weapon name %s\n", weaponName));
	ent->s.weapon = weapon;
}

// 00618500  game_mp/g_scr_main_mp.cpp:3512 (1402D4520)
void ScrCmd_Delete(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (ent->client)
		SCR_ERROR("Cannot delete a client entity");
	if (level.currentEntityThink == ent->s.number)
		SCR_ERROR("Cannot delete entity during its think");
	// Scr_Notify, Scr_NotifyNum
	LocalClientNum_t clientNum = Com_LocalClients_GetPrimary();
	unsigned int stringValue = scr_const.death;
	unsigned int id = FindEntityId(SCRIPTINSTANCE_SERVER, ent->s.number, 0, clientNum);
	Scr_NotifyId(SCRIPTINSTANCE_SERVER, clientNum, id, stringValue, 0);
	G_FreeEntity(ent);
}

// 00619150  game_mp/g_scr_main_mp.cpp:4110 (1402D54C0)
void ScrCmd_ShowToPlayer(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	int clientNum = Scr_GetEntity(0)->s.number;
	if (clientNum >= MAX_CLIENTS)
	{
		SCR_ERROR("showToClient error: param must be a client entity\n");
		return;
	}
	ent->s.lerp.eFlags &= ~EF_INVISIBLE;
	ent->s.clientMask[clientNum >> 5] &= ~(1 << (clientNum & 31));
}

// 00619D80  game_mp/g_scr_main_mp.cpp:4672 (1402D6320)
void GScr_DisconnectPaths(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (!(ent->flags & FL_DYNAMICPATH))
	{
		if (ent->classname == scr_const.script_brushmodel)
			SCR_ERROR("script_brushmodel must have DYNAMICPATH set to disconnect paths");
		SCR_ERROR(va("entity of type '%s' cannot disconnect paths.\n \n ", SL_ConvertToString(ent->classname)));
	}
	Path_DisconnectPathsForEntity(ent);
	Bot_InvalidatePaths();
}

// 0061A610  game_mp/g_scr_main_mp.cpp:5089 (1402D7370)
void GScr_TriggerIgnoreTeam(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (ent->classname != scr_const.trigger_radius && ent->classname != scr_const.trigger_box &&
	    ent->classname != scr_const.trigger_radius_use)
	{
		SCR_ERROR(va("triggerignoreteam: trigger entity must be of type %s, %s or %s",
		             SL_ConvertToString(scr_const.trigger_radius), SL_ConvertToString(scr_const.trigger_box),
		             SL_ConvertToString(scr_const.trigger_radius_use)));
	}
	ent->trigger.ignoreTeam = true;
}

// 0061A880  game_mp/g_scr_main_mp.cpp:5169 (1402D7740)
void GScr_MissileDroneSetVisible(scr_entref_t entref)
{
	enum { MISSILE_GUIDANCE_DRONE = 7, EF_DRONE_VISIBLE = 0x400000 };
	gentity_t *ent = GetEntity(entref);
	int visible = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	if (ent->classname != scr_const.rocket)
		SCR_ERROR(va("Entity %i is not a rocket\n", ent->s.number));
	if (bg_weaponVariantDefs[ent->s.weapon.weaponIdx]->weapDef->guidedMissileType != MISSILE_GUIDANCE_DRONE)
		SCR_ERROR(va("Entity %i is not of guidance type Drone\n", ent->s.number));
	if (visible)
		ent->s.lerp.eFlags |= EF_DRONE_VISIBLE;
	else
		ent->s.lerp.eFlags &= ~EF_DRONE_VISIBLE;
}

// 0061E1A0  game_mp/g_scr_main_mp.cpp:7996 (1402DDC00)
void GScr_SetBurn(scr_entref_t entref)
{
	float time = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0);
	if (time < 0.0f)
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 1, "Time must be positive");
	ClientNum_t clientNum = EffectClientNum(entref, "setburn() called on an invalid client entity.\n");
	SV_GameSendServerCommand(clientNum, SV_CMD_RELIABLE, va("%c %i", 'W', static_cast<int>(time * 1000.0f)));
}

// 0061E2B0  game_mp/g_scr_main_mp.cpp:8052 (1402DDD80)
void GScr_SetElectrified(scr_entref_t entref)
{
	float time = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0);
	if (time < 0.0f)
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 1, "Time must be positive");
	ClientNum_t clientNum = EffectClientNum(entref, "setelectrified() called on an invalid client entity.\n");
	SV_GameSendServerCommand(clientNum, SV_CMD_RELIABLE, va("%c %i", 'Y', static_cast<int>(time * 1000.0f)));
}

// 0061E4A0  game_mp/g_scr_main_mp.cpp:8221 (1402DE390)
void GScr_SetWaterDrops(scr_entref_t entref)
{
	int count = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	if (count < 0)
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 1, "Count must be either zero, or a positive number");
	ClientNum_t clientNum = EffectClientNum(entref, "setwaterdrops() called on an invalid client entity.\n");
	SV_GameSendServerCommand(clientNum, SV_CMD_RELIABLE, va("%c %i", 'p', count));
}

// 0061EAA0  game_mp/g_scr_main_mp.cpp:8489 (1402DEC20)
void Scr_PrecacheShellShock()
{
	if (!level.initializing)
		SCR_ERROR("precacheShellShock must be called before any wait statements in the gametype or level script\n");
	const char *name = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	int index = G_FindLowercaseConfigstringIndex(name, CS_SHELLSHOCKS, MAX_SHELLSHOCKS);
	if (!BG_LoadShellShockDvars(name))
		Com_Error(ERR_DROP, "\x15" "couldn't find shell shock '%s' -- see console\n", name);
	BG_SetShellShockParmsFromDvars(reinterpret_cast<shellshock_parms_t *>(bg_shellshockParms[index]));
}

// 0061EB00  game_mp/g_scr_main_mp.cpp:8505 (1402DED30)
void Scr_PrecacheItem()
{
	if (!level.initializing)
		SCR_ERROR("precacheItem must be called before any wait statements in the gametype or level script\n");
	const char *name = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	Weapon weapon = BG_GetWeaponForFullName(name, G_GetWeaponForName_Internal);
	if (!weapon.weaponData || !weapon.weaponIdx)
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, va("unknown weapon '%s'", name));
}

// 006E6E30  server_mp/sv_client_mp.cpp:3351 (inlined): with all 32 taken by others nothing changes
static void SV_FX_SetVisBlocker(const gentity_t *ent, float radius)
{
	sv_FxVisBlock_t *slot = nullptr;
	for (sv_FxVisBlock_t &block : level.fxVisibilityEnts)
	{
		if (!block.fxEnt && !slot)
			slot = &block;
		if (block.fxEnt == ent)
		{
			block.radius = radius;
			return;
		}
	}
	if (slot)
	{
		slot->radius = radius;
		slot->fxEnt = ent;
	}
}

// 00620C90  game_mp/g_scr_main_mp.cpp:9514 (1402E17A0)
void Scr_FXBlockSight()
{
	gentity_t *ent = Scr_GetEntity(0);
	if (ent->s.eType != ET_GENERAL)
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, "FXSightBlock: entity must be ET_GENERAL type");
	SV_FX_SetVisBlocker(ent, Scr_GetFloat(SCRIPTINSTANCE_SERVER, 1));
}

// 006210F0  game_mp/g_scr_main_mp.cpp:9719 (1402E1D40)
void Scr_CreateStreamerHint()
{
	vec3_t origin;
	Scr_GetVector(SCRIPTINSTANCE_SERVER, 0, origin);
	gentity_t *ent = G_Spawn();
	G_SetOrigin(ent, origin);
	ent->flags |= FL_SUPPORTS_LINKTO;
	ent->s.eType = ET_STREAMER_HINT;
	ent->s.lerp.pos.trType = 0;
	ent->s.lerp.u.streamerHint.factor = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 1);
	if (ent->s.lerp.u.streamerHint.factor < 0.0f)
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 1, "streamer hint factor is negative");
	SV_LinkEntity(ent);
	Scr_AddEntity(ent);
}

// 006221A0  game_mp/g_scr_main_mp.cpp:10286 (1402E3290): the names players asked for since the last call become the
// ones shown
void GScr_UpdateClientNames()
{
	if (!level.manualNameChange)
		SCR_ERROR("Only works in [manual_change] mode");
	for (int i = 0; i < level.maxclients; ++i)
	{
		gclient_t *client = &level.clients[i];
		if (client->connected == CON_CONNECTED && strcmp(client->name, client->newnetname))
		{
			I_strncpyz(client->name, client->newnetname, sizeof(client->name));
			ClientUserinfoChanged(static_cast<ClientNum_t>(i));
		}
	}
}

// 00622380  game_mp/g_scr_main_mp.cpp:10381 (1402E35B0)
void GScr_GetPartName()
{
	const XModel *model = SV_XModelGet(Scr_GetString(SCRIPTINSTANCE_SERVER, 0));
	unsigned int index = Scr_GetInt(SCRIPTINSTANCE_SERVER, 1);
	if (index >= model->numBones)
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 1, va("index out of range (0 - %d)", model->numBones - 1));
	unsigned int name = model->boneNames[index];
	if (!name)
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, "bad model");
	Scr_AddConstString(SCRIPTINSTANCE_SERVER, name);
}

// 00622CB0  game_mp/g_scr_main_mp.cpp:10673 (1402E4310)
void GScr_SetViewModelDepthOfField(scr_entref_t entref)
{
	gentity_t *ent = GetPlayerEntity(entref);
	float start = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0);
	float end = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 1);
	if (start < 0.0f)
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, "start must be >= 0");
	if (end < 0.0f)
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 1, "end must be >= 0");
	if (start >= end)
	{
		start = 0.0f;
		end = 0.0f;
	}
	ent->client->ps.dofViewmodelStart = start;
	ent->client->ps.dofViewmodelEnd = end;
}

// 00622D60  game_mp/g_scr_main_mp.cpp:10701 (1402E43F0)
void GScr_ViewKick(scr_entref_t entref)
{
	gentity_t *ent = GetPlayerEntity(entref);
	int damage = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	ent->client->damage_blood = (damage * ent->maxHealth + 50) / 100;
	if (ent->client->damage_blood < 0)
		SCR_ERROR(va("viewkick: damage %g < 0\n", Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0)));
	vec3_t origin;
	Scr_GetVector(SCRIPTINSTANCE_SERVER, 1, origin);
	gclient_t *client = ent->client;
	client->damage_from.x = client->ps.origin.x - origin.x;
	client->damage_from.y = client->ps.origin.y - origin.y;
	client->damage_from.z = client->ps.origin.z - origin.z;
}

// 00623600  game_mp/g_scr_main_mp.cpp:10995 (1402E51A0)
void GScr_LoadMap()
{
	const char *mapname = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	if (!SV_MapExists(mapname))
		return;
	if (level.finished)
		SCR_ERROR(level.finished == 2 ? "map already called" : "exitlevel already called");
	level.finished = 2;
	level.savepersist = 0;
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) > 1)
		level.savepersist = Scr_GetInt(SCRIPTINSTANCE_SERVER, 1);
	const char *command = va("map %s\n", mapname);
	Cbuf_AddText(Com_LocalClients_GetPrimary(), command);
}

// 006246F0  game_mp/g_scr_main_mp.cpp:12024 (1402E71B0)
void GScr_SetPlayerFinalForMatchRecording()
{
	gentity_t *ent = Scr_GetEntity(0);
	if (!ent)
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, "recordplayermatchend Error: param 0 is not an entity.");
	if (!ent->client)
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, "recordplayermatchend Error: param 0 is not an player.");
	MatchRecordEnd(ent->client);
}

// 006F26D0  server_mp/sv_main_mp.cpp:3156 (inlined)
static int SV_GetAssignedTeam(int clientNum)
{
	if (svs.clients[clientNum].bIsTestClient)
		return 0;
	const SessionUser &user = g_serverSession.users[clientNum];
	if (!user.registered || !user.xuid)
		return 0;
	return Party_GetAssignedTeam(&g_lobbyData, user.xuid);
}

// 00624750  game_mp/g_scr_main_mp.cpp:12060 (1402E7290)
void GScr_GetAssignedTeam()
{
	gentity_t *ent = Scr_GetEntity(0);
	if (!ent)
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, "getAssignedTeam Error: param 1 is not an entity.");
	Scr_AddTeam(SCRIPTINSTANCE_SERVER, SV_GetAssignedTeam(ent->s.number));
}

// 00624960  game_mp/g_scr_main_mp.cpp:12264 (1402E76A0)
void GScr_GetBaseWeaponItemIndex()
{
	int itemIndex = G_GetBaseWeaponItemIndex(Scr_GetString(SCRIPTINSTANCE_SERVER, 0), nullptr, nullptr);
	if (itemIndex == -1)
	{
		SCR_ERROR(va("GetBaseWeaponItemIndex: invalid weapon %s passed.", Scr_GetString(SCRIPTINSTANCE_SERVER, 0)));
		itemIndex = 0;
	}
	Scr_AddInt(SCRIPTINSTANCE_SERVER, itemIndex);
}

// 006249B0  game_mp/g_scr_main_mp.cpp:12289 (1402E7780)
void GScr_GetGameTypeEnumFromName()
{
	const char *name = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	Scr_GetInt(SCRIPTINSTANCE_SERVER, 1);  // hardcore: not looked at
	int gameType = LiveStats_GetGameTypeIndexFromRef(name);
	if (gameType != -1)
	{
		Scr_AddInt(SCRIPTINSTANCE_SERVER, gameType);
		return;
	}
	SCR_ERROR(va("GetGameTypeEnumFromName: Invalid gametype parameter: '%s' supplied to GetGameTypeEnumFromName",
	             name ? name : "unknown"));
	Scr_AddInt(SCRIPTINSTANCE_SERVER, 0);
}

// bgame/bg_unlockable_items.cpp's item table lookup (inlined)
static itemInfo_t *BG_UnlockablesGetItemInfo(int itemIndex)
{
	if (itemIndex >= MAX_UNLOCKABLE_ITEMS || itemIndex == -1 || !s_unlockableItems.itemTable[itemIndex].isValid)
		return nullptr;
	return &s_unlockableItems.itemTable[itemIndex];
}

// bgame/bg_unlockable_items_mp.cpp (inlined): 1 for an attachment the item can have
static int BG_UnlockablesGetItemAttachmentAllocationCost(int itemIndex, int attachmentNum)
{
	if (!attachmentNum)
		return 0;
	itemInfo_t *itemInfo = BG_UnlockablesGetItemInfo(itemIndex);
	return itemInfo && attachmentNum <= itemInfo->numAttachments[0];
}

// 00625900  game_mp/g_scr_main_mp.cpp:13332 (1402E8F70)
void GScr_GetItemAttachmentAllocationCost()
{
	int itemIndex = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	int attachmentNum = Scr_GetInt(SCRIPTINSTANCE_SERVER, 1);
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) != 2)
		SCR_ERROR("GetItemAttachmentAllocationCost requires at 2 parameters.");
	Scr_AddInt(SCRIPTINSTANCE_SERVER, BG_UnlockablesGetItemAttachmentAllocationCost(itemIndex, attachmentNum));
}

// 00625A90  game_mp/g_scr_main_mp.cpp:13487 (1402E9620)
void GScr_SetIgnoreEntForTrigger(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (ent->classname != scr_const.trigger_radius_use)
	{
		SCR_ERROR(va("setperkfortrigger: trigger entity must be of type %s",
		             SL_ConvertToString(scr_const.trigger_radius_use)));
	}
	ent->s.otherEntityNum = static_cast<short>(Scr_GetEntity(0)->s.number);
}

// 00625D20  game_mp/g_scr_main_mp.cpp:13576 (1402E9AD0)
void GScr_ReleaseClaimedTrigger(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (ent->classname != scr_const.trigger_use && ent->classname != scr_const.trigger_use_touch)
	{
		SCR_ERROR(va("releaseclaimedtrigger: trigger entity must be of type %s or %s",
		             SL_ConvertToString(scr_const.trigger_use), SL_ConvertToString(scr_const.trigger_use_touch)));
	}
	ent->trigger.singleUserEntIndex = ENTITYNUM_NONE;
}

// 006271F0  game_mp/g_scr_main_mp.cpp:14602 (1402EB900)
void GScr_GiveAchievement(scr_entref_t entref)
{
	const char *name = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	if (!*name)
		SCR_ERROR("giveachievement: achievement must be named");
	gentity_t *ent = GetEntity(entref);
	if (!ent || !ent->client)
		SCR_ERROR("giveachievement: entity must be a player entity");
	SV_GameSendServerCommand(static_cast<ClientNum_t>(ent->s.number), SV_CMD_RELIABLE, va("%c %s", '#', name));
}

// 00630520  game_mp/g_scr_main_mp.cpp:14692 (1402EBB40)
void GScr_SetMissileOwner(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (ent->s.eType != ET_MISSILE)
		SCR_ERROR("SetMissileOwner called on non-missile ent");
	gentity_t *owner = Scr_GetEntity(0);
	int ownerIndex = static_cast<int>(owner->client - level.clients);
	ent->s.lerp.teamAndOwnerIndex = static_cast<short>((ent->s.lerp.teamAndOwnerIndex & 0xF) | ownerIndex << 4);
	ent->s.lerp.u.missile.parentClientNum = owner->s.clientNum;
	ent->ownerNum.setEnt(owner);
}

// clientscript/cscr_animtree.cpp: the animation trees the scripts use
struct scrAnimPub_t
{
	unsigned int animtrees;
	unsigned int animtree_node;
	unsigned int animTreeNames;
	const void *xanim_lookup[2][128];  // XAnim_s
	unsigned int xanim_num[2];
	unsigned int animTreeIndex;
	bool animtree_loading;
};
static_assert(__builtin_offsetof(scrAnimPub_t, xanim_num) == 0x810, "scrAnimPub_t.xanim_num");
extern scrAnimPub_t gScrAnimPub;

// 0081D490  clientscript/cscr_animtree.cpp:1047 (inlined): 0 for a tree it doesn't know
static int Scr_GetAnimsIndex(const void *anims)
{
	unsigned int i;
	for (i = gScrAnimPub.xanim_num[1]; i && gScrAnimPub.xanim_lookup[1][i] != anims; --i)
		;
	return i;
}

// 006006C0  game/g_player_corpse.cpp:93 (inlined): the first corpse's for an entity that has none
static int G_GetPlayerCorpseIndex(const gentity_t *ent)
{
	for (int i = 0; i < 4; ++i)
	{
		if (g_scr_data.playerCorpseInfo[i].entnum == ent->s.number)
			return i;
	}
	return 0;
}

// 006274A0  game_mp/g_scr_main_mp.cpp:14869 (1402EC060)
void GScr_GetCorpseAnim(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (ent->s.eType != ET_PLAYER_CORPSE)
	{
		SCR_ERROR(va("Only valid on player corpses"));
		return;
	}
	const void *anims = *reinterpret_cast<const void *const *>(g_scr_data.playerCorpseInfo[G_GetPlayerCorpseIndex(ent)].tree);
	unsigned int animIndex = static_cast<unsigned short>(ent->s.animState & ~ANIM_TOGGLEBIT);
	unsigned int animTree = Scr_GetAnimsIndex(anims);
	VariableValue *value = IncInParam(SCRIPTINSTANCE_SERVER);  // Scr_AddAnim
	value->type = VAR_ANIMATION;
	value->u.intValue = animIndex | animTree << 16;
}

// 006281B0  game_mp/g_scr_main_mp.cpp:15601 (1402ED550): what a spawn influencer's type is attached to
void InfluencerTypeValidation(int type, gentity_t *ent, const char *functionName)
{
	const char *usage;
	switch (type)
	{
	case 1:
		if (ent && ent->client)
			return;
		usage = "USAGE: %s type PLAYER can only be called on players\n";
		break;
	case 2:
		if (ent && ent->client)
			return;
		usage = "USAGE: %s type WEAPON can only be called on players\n";
		break;
	case 5:
		if (ent && ent->client)
			return;
		usage = "USAGE: %s type SQUAD can only be called on players\n";
		break;
	case 3:
		if (ent && ent->actor)
			return;
		usage = "USAGE: %s type DOG can only be called on dogs\n";
		break;
	case 4:
		if (ent && ent->vehicle)
			return;
		usage = "USAGE: %s type VEHICLE can only be called on vehicles\n";
		break;
	default:
		return;
	}
	SCR_ERROR(va(usage, functionName));
}

// game_mp/spawnsystem_mp.cpp: what the spawn system knows of each client
struct SpawnClientData
{
	int lastSpawnInstanceId;
	int lastSpawnId;
	int lastSpawnTime;
	int flags;
	unsigned char unknown10[0x2C - 0x10];
};
static_assert(sizeof(SpawnClientData) == 0x2C, "SpawnClientData");
extern SpawnClientData store_spawnClientData[MAX_CLIENTS];  // name made up: spawnSystem.clientData

// 00628260  game_mp/g_scr_main_mp.cpp:15636 (1402ED620)
void GScr_SetSpawnClientFlag(scr_entref_t entref)
{
	enum { SCDFL_DISABLE_LOGGING = 4 };
	gentity_t *ent = GetEntity(entref);
	if (!I_stricmp(Scr_GetString(SCRIPTINSTANCE_SERVER, 0), "SCDFL_DISABLE_LOGGING"))
		store_spawnClientData[ent->client->ps.clientNum].flags |= SCDFL_DISABLE_LOGGING;
}

// 0062A9A0  game_mp/g_scr_main_mp.cpp:17053 (1402F0E10): the game only tells the client; the server also hashes the
// values it kept
void GScr_RecordLeaguePreLoser(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (!ent->client)
		SCR_ERROR("RecordLeaguePreLoser: entity must be a player entity");
	int clientNum = ent->s.number;
	if (Com_GameMode_IsMode(GAMEMODE_LEAGUE_MATCH) && ent->client->connected == CON_CONNECTED &&
	    !SV_IsTestClient(clientNum))
	{
		SV_GameSendServerCommand(static_cast<ClientNum_t>(clientNum), SV_CMD_RELIABLE, va("%c \"%i\" %i", '_', 3, 0));
	}
}

// 0062AC00  game_mp/g_scr_main_mp.cpp:17301 (1402F11A0)
void GScr_SetNemesisXuid(scr_entref_t entref)
{
	const char *xuid = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	gentity_t *ent = GetEntity(entref);
	if (!ent->client)
	{
		SCR_ERROR("setnemesisxuid: entity must be a player entity");
		return;
	}
	if (!xuid)
		return;
	ddlState_t state;
	DDL_MoveTo(&s_playerStatsRootState, &state, 2, "AfterActionReportStats", "nemesisXuid");
	ddlValue_t value;
	value.uint64Value = _strtoui64(xuid, nullptr, 16);  // StringToXUID
	SV_SetClientStat(static_cast<ClientNum_t>(ent->s.number), &state, value);
}

// 0062BB60  game_mp/g_scr_main_mp.cpp:18680 (1402F2770)
void GScr_GetMoverEnt(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (!ent->client)
	{
		SCR_ERROR("GetMoverEnt can only be called on a player.");
		return;
	}
	int moverEntityNum = ent->client->ps.moverEntityNum;
	if (moverEntityNum >= ENTITYNUM_NONE)
		return;
	if (g_entities[moverEntityNum].r.inuse)
		Scr_AddEntity(&g_entities[moverEntityNum]);
	else
		IncInParam(SCRIPTINSTANCE_SERVER)->type = VAR_UNDEFINED;  // Scr_AddUndefined
}

// 0062BCB0  game_mp/g_scr_main_mp.cpp:18752 (1402F2940)
XAnimTree_s *GScr_GetEntAnimTree(gentity_t *ent)
{
	XAnimTree_s *tree = ent->pAnimTree;
	if (!tree)
	{
		SCR_ERROR(va("entity of type '%s', classname '%s', origin (%f, %f, %f) does not have an animation tree",
		             store_entityTypeNames[ent->s.eType], SL_ConvertToString(ent->classname), ent->currentOrigin.x,
		             ent->currentOrigin.y, ent->currentOrigin.z));
	}
	return tree;
}

// 006307C0  game_mp/g_scr_main_mp.cpp:18782 (1402F29F0)
void GScr_ClearAnim(scr_entref_t entref)
{
	XAnimTree_s *tree = GScr_GetEntAnimTree(GetEntity(entref));
	unsigned int animIndex = Scr_GetAnim(SCRIPTINSTANCE_SERVER, 0, tree).index;
	float blendTime = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 1);
	// XAnimClearTreeGoalWeights
	if (unsigned int infoIndex = XAnimGetInfoIndex(tree, animIndex))
		XAnimClearTreeGoalWeightsInternal(tree, infoIndex, blendTime, 1, -1);
}

// game_mp/g_public_mp.h: an animation a script plays on an entity
struct animscripted_t
{
	unsigned char unknown0[0x60];
	unsigned short anim;
	unsigned char unknown62[0x80 - 0x62];
};
static_assert(sizeof(animscripted_t) == 0x80, "animscripted_t");
extern unsigned char *store_memoryTreeNodes;  // name made up: gScrMemTreeGlob.nodes, 24 bytes each

// 006309F0  game_mp/g_scr_main_mp.cpp:19244 (1402F38F0), with game_mp/g_scr_main_mp.cpp:19105 G_StopAnimScripted,
// Actor_PopState and MT_Free inlined
void ScrCmd_stopanimscripted(scr_entref_t entref)
{
	enum { AIS_SCRIPTEDANIM = 9, AIS_TRANSITION_POP = 3 };
	gentity_t *ent = GetEntity(entref);
	actor_t *actor = ent->actor;
	if (actor && actor->eSimulatedState[actor->simulatedStateLevel] == AIS_SCRIPTEDANIM)
	{
		actor->transitions[actor->transitionCount].eTransition = AIS_TRANSITION_POP;
		actor->transitions[actor->transitionCount].eState = 0;
		++actor->transitionCount;
		Actor_SimplifyStateTransitions(actor);
		--actor->simulatedStateLevel;
	}
	if (ent->s.eType == ET_SCRIPTMOVER)
		ent->s.lerp.u.scriptMover.animScriptedAnim = 0;
	animscripted_t *scripted = ent->actorInfo.scripted;
	if (!scripted)
		return;
	if (scripted->anim)
	{
		if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) && gScrVmPub[SCRIPTINSTANCE_SERVER].top->type != VAR_UNDEFINED)
			Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0);  // the blend time: only the server's debug print uses it
		GScr_GetEntAnimTree(ent);
	}
	MT_FreeIndex(static_cast<unsigned int>((reinterpret_cast<unsigned char *>(scripted) - store_memoryTreeNodes) / 24),
	             sizeof(animscripted_t));
	ent->actorInfo.scripted = nullptr;
}

// 0062E820  game_mp/g_scr_main_mp.cpp:20886 (1402F5BD0)
const char *Scr_GetGameTypeNameForScript(const char *gameTypeScript)
{
	for (int i = 0; i < g_scr_data.gametype.iNumGameTypes; ++i)
	{
		if (!I_stricmp(g_scr_data.gametype.list[i].pszScript, gameTypeScript))
			return g_scr_data.gametype.list[i].pszName;
	}
	return nullptr;
}

// ---- more of them, by server address ----

// 00615780  game_mp/g_scr_main_mp.cpp:1410 (1402D0A60)
void GScr_SpawnCollision()
{
	enum { EF_COLLISION = 0x200 };  // descriptive
	const char *modelName = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	unsigned int targetname = Scr_GetConstString(SCRIPTINSTANCE_SERVER, 1);
	vec3_t origin;
	vec3_t angles;
	Scr_GetVector(SCRIPTINSTANCE_SERVER, 2, origin);
	Scr_GetVector(SCRIPTINSTANCE_SERVER, 3, angles);
	gentity_t *ent = G_Spawn();
	Scr_SetString(&ent->classname, scr_const.script_model);
	ent->model = *modelName ? static_cast<unsigned short>(G_ModelIndex(modelName)) : 0;  // G_SetModel
	if (!ent->model)
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, va("SpawnCollision: Collision model name %s is not valid.", modelName));
	Scr_SetString(&ent->targetname, targetname);
	ent->currentOrigin = origin;
	ent->currentAngles = angles;
	ent->s.lerp.apos.trBase = angles;
	G_CallSpawnEntity(ent);
	ent->s.lerp.eFlags |= EF_COLLISION;
	Scr_AddEntity(ent);
}

// 006164C0  game_mp/g_scr_main_mp.cpp:2085 (1402D1FC0)
void ScrCmd_SetPhysParams(scr_entref_t entref)
{
	if (!Com_SessionMode_IsMode(SESSIONMODE_ZOMBIES))
	{
		SCR_ERROR("Invalid call to SetPhysParams()\n");
		return;
	}
	gentity_t *ent = GetEntity(entref);
	if (!ent->actor)
		SCR_ERROR("setphysparams must be called on an AI only.");
	float halfWidth = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0);
	float bottom = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 1);
	float top = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 2);
	ent->mins.x = -halfWidth;
	ent->mins.y = -halfWidth;
	ent->mins.z = bottom;
	ent->maxs.x = halfWidth;
	ent->maxs.y = halfWidth;
	ent->maxs.z = top;
	ent->actor->Physics.vMins = ent->mins;
	ent->actor->Physics.vMaxs = ent->maxs;
}

// 006193B0  game_mp/g_scr_main_mp.cpp:4250 (1402D5840)
void GScr_SetMode(scr_entref_t entref)
{
	enum { TURRET_MODE_MASK = 3 };
	gentity_t *ent = GetEntity(entref);
	if (!ent->pTurretInfo)
		SCR_ERROR(va("entity type '%s' is not a turret", SL_ConvertToString(ent->classname)));
	TurretInfo *turret = ent->pTurretInfo;
	unsigned int mode = Scr_GetConstString(SCRIPTINSTANCE_SERVER, 0);
	if (mode == scr_const.auto_ai)
		turret->flags = (turret->flags & ~TURRET_MODE_MASK) | 3;
	else if (mode == scr_const.manual)
		turret->flags = turret->flags & ~TURRET_MODE_MASK;
	else if (mode == scr_const.manual_ai)
		turret->flags = (turret->flags & ~TURRET_MODE_MASK) | 1;
	else if (mode == scr_const.auto_nonai)
		turret->flags = (turret->flags & ~TURRET_MODE_MASK) | 2;
	else
		SCR_ERROR("Error setting the mode of a turret.\n");
}

// 00619850  game_mp/g_scr_main_mp.cpp:4433 (1402D5DE0)
void GScr_SetConvergenceTime(scr_entref_t entref)
{
	enum { CONVERGENCE_PITCH = 0, CONVERGENCE_YAW = 1 };
	gentity_t *ent = GetEntity(entref);
	if (!ent->pTurretInfo)
	{
		SCR_ERROR(va("entity type '%s' is not a turret", SL_ConvertToString(ent->classname)));
		if (!ent->pTurretInfo)
			return;
	}
	int type = CONVERGENCE_YAW;
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) > 1)
	{
		const char *name = Scr_GetString(SCRIPTINSTANCE_SERVER, 1);
		if (strcmp(name, "yaw"))
		{
			if (strcmp(name, "pitch"))
				SCR_ERROR("Convergence type should be either 'pitch' or 'yaw'");
			else
				type = CONVERGENCE_PITCH;
		}
	}
	float time = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0);
	ent->pTurretInfo->convergenceTime[type] = static_cast<int>(time * 1000.0f);
}

// name made up: the triggers a player can use, as the commands about them test
static bool IsUsableTrigger(const gentity_t *ent)
{
	return ent->classname == scr_const.trigger_use || ent->classname == scr_const.trigger_use_touch ||
	       ent->classname == scr_const.trigger_radius || ent->classname == scr_const.trigger_box ||
	       ent->classname == scr_const.trigger_radius_use;
}
// name made up: the error for another entity, with the five class names
static void UsableTriggerError(const char *format)
{
	SCR_ERROR(va(format, SL_ConvertToString(scr_const.trigger_use), SL_ConvertToString(scr_const.trigger_use_touch),
	             SL_ConvertToString(scr_const.trigger_radius), SL_ConvertToString(scr_const.trigger_box),
	             SL_ConvertToString(scr_const.trigger_radius_use)));
}

// name made up: the end of both hint string commands
static unsigned char HintStringIndex(int firstParam, int lastParam)
{
	char hint[1024];
	int index;
	Scr_ConstructMessageString(firstParam, lastParam, "Hint String", hint, sizeof(hint));
	if (!G_GetHintStringIndex(&index, hint))
		SCR_ERROR(va("Too many different hintstring values. Max allowed is %i different strings", 96));
	return static_cast<unsigned char>(index);
}

// 0061A310  game_mp/g_scr_main_mp.cpp:4891 (1402D6C60)
void GScr_SetHintString(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (!IsUsableTrigger(ent) && ent->s.eType != ET_SCRIPTMOVER)
	{
		SCR_ERROR("The setHintString command only works on trigger_use, trigger_radius, trigger_box, trigger_radius_use, "
		          "trigger_use_touch, or script mover entities.\n");
	}
	if (Scr_GetType(SCRIPTINSTANCE_SERVER, 0) == VAR_STRING && !I_stricmp(Scr_GetString(SCRIPTINSTANCE_SERVER, 0), ""))
	{
		ent->s.scale = 0xFF;
		return;
	}
	ent->s.scale = HintStringIndex(0, Scr_GetNumParam(SCRIPTINSTANCE_SERVER) - 1);
}

// 0061A440  game_mp/g_scr_main_mp.cpp:4935 (1402D6E50)
void GScr_SetHintStringForPerk(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (ent->s.eType != ET_SCRIPTMOVER)
		SCR_ERROR("The SetHintStringForPerk command only works on script mover entities.\n");
	int perk = BG_GetPerkIndexForName(Scr_GetString(SCRIPTINSTANCE_SERVER, 0));
	if (Scr_GetType(SCRIPTINSTANCE_SERVER, 1) == VAR_STRING && !I_stricmp(Scr_GetString(SCRIPTINSTANCE_SERVER, 1), ""))
		return;
	ent->s.hardline.hintString = HintStringIndex(1, 1);
	ent->s.hardline.perk = static_cast<unsigned char>(perk > 63 ? 0 : perk);
}

// 0061B3B0  game_mp/g_scr_main_mp.cpp:5776 (1402D8B20): as wide and as long as an entity, or the two numbers given
void Scr_Objective_SetSize()
{
	int index = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	if (index < 0 || index > 31)
	{
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0,
		               va("index %i is an illegal objective index. Valid indexes are 0 to %i\n", index, 31));
	}
	objective_t *objective = &level.objectives[index];
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) == 2)
	{
		gentity_t *ent = Scr_GetEntity(1);
		if (!ent)
		{
			Scr_ParamError(SCRIPTINSTANCE_SERVER, 1, "Illegal entity parameter for Objective_SetSize.");
			return;
		}
		objective->size.x = ent->maxs.x - ent->mins.x;
		objective->size.y = ent->maxs.y - ent->mins.y;
		return;
	}
	float y = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 2);
	float x = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 1);
	objective->size.x = x;
	objective->size.y = y;
}

// 0061B740  game_mp/g_scr_main_mp.cpp:5997 (1402D8FD0): the arguments one after the other, as many as fit
void GScr_LogPrint()
{
	char string[1024];
	string[0] = 0;
	int length = 0;
	int numParams = Scr_GetNumParam(SCRIPTINSTANCE_SERVER);
	for (int i = 0; i < numParams; ++i)
	{
		const char *text = Scr_GetString(SCRIPTINSTANCE_SERVER, i);
		length += static_cast<int>(strlen(text));
		if (length >= static_cast<int>(sizeof(string)))
			break;
		I_strncat(string, sizeof(string), text);
	}
	G_LogPrintf(string);
}

// 0061B920  game_mp/g_scr_main_mp.cpp:6116 (1402D9370)
void GScr_ReviveObituary()
{
	enum { EV_REVIVE_OBITUARY = 0x77 };  // descriptive
	gentity_t *ent = Scr_GetEntity(0);
	if (ent->s.eType != ET_PLAYER)
	{
		SCR_ERROR("Can only call ReviveObituary on player entities");
		return;
	}
	gentity_t *event = G_TempEntity(vec3_origin, EV_REVIVE_OBITUARY);
	event->s.eventParms[0] = static_cast<unsigned short>(ent->client->ps.clientNum);
	event->s.clientMask[0] = -1;
	for (int i = 0; i < level.num_entities; ++i)  // for his own team only
	{
		const gclient_t *client = g_entities[i].client;
		if (client && client->team == ent->client->team)
			event->s.clientMask[client->ps.clientNum >> 5] &= ~(1 << (client->ps.clientNum & 31));
	}
}

// 0061BE10  game_mp/g_scr_main_mp.cpp:6364 (1402D9B80): a menu GScr_PrecacheMenu made a configstring of
int GScr_GetScriptMenuIndex(const char *menu)
{
	for (int i = 0; i < 32; ++i)
	{
		char configstring[1024];
		SV_GetConfigstring(CS_SCRIPT_MENUS + i, configstring, sizeof(configstring));
		if (!I_stricmp(configstring, menu))
			return i;
	}
	SCR_ERROR(va("Menu '%s' was not precached\n", menu));
	return 0;
}

// bgame/bg_weapons_util.cpp:371, bgame/bg_weapons_attachment.cpp:108 and :296 (inlined)
extern const char *s_attachmentNames[] __asm__("t6s@bgame/bg_weapons_attachment.cpp@@s_attachmentNames");
extern AttachmentTableEntry s_weaponTableAttachments[] __asm__("t6s@bgame/bg_weapons_attachment.cpp@@s_weaponTableAttachments");
extern int s_numWeaponTableAttachments __asm__("t6s@bgame/bg_weapons_attachment.cpp@@s_numWeaponTableAttachments");
static bool BG_WeaponHasAttachment(Weapon weapon, unsigned int attachment)
{
	const WeaponVariantDef *variant = bg_weaponVariantDefs[weapon.weaponIdx];
	if (!variant->attachments[0] && variant->iAttachments & 1 << attachment)
		return true;
	return weapon.attachment1 == attachment || weapon.attachment2 == attachment || weapon.attachment3 == attachment;
}
static const char *BG_GetAttachmentName(int index)
{
	return index == ATTACHMENT_INVALID ? nullptr : s_attachmentNames[index];
}
static int BG_GetAttachmentPointIndexFromAttachment(int attachment)
{
	for (int i = 0; i < s_numWeaponTableAttachments; ++i)
	{
		if (s_weaponTableAttachments[i].isValid && s_weaponTableAttachments[i].attachmentIndex == attachment)
			return s_weaponTableAttachments[i].attachmentPointIndex;
	}
	return 0;
}

// 0061C610  game_mp/g_scr_main_mp.cpp:6740 (1402DAC90): the weapon's sight, "" when he isn't looking through it
void GScr_GetWeaponOptic(scr_entref_t entref)
{
	enum { ATTACHMENT_POINT_TOP = 1 };
	const char *attachmentName = "";
	gentity_t *ent = GetPlayerEntity(entref);
	const char *weaponName = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	Weapon weapon = BG_GetWeaponForFullName(weaponName, G_GetWeaponForName_Internal);
	Scr_VerifyWeaponIndex(weapon, weaponName);
	if (weapon.weaponData && weapon.weaponIdx && weapon.attachment1)
	{
		for (int attachment = 1; attachment < ATTACHMENT_INVALID; ++attachment)
		{
			if (BG_WeaponHasAttachment(weapon, attachment) &&
			    BG_GetAttachmentPointIndexFromAttachment(attachment) == ATTACHMENT_POINT_TOP &&
			    ent->client->ps.fWeaponPosFrac == 1.0f)
			{
				attachmentName = BG_GetAttachmentName(attachment);
				break;
			}
		}
	}
	Scr_AddString(SCRIPTINSTANCE_SERVER, attachmentName);
}

extern const dvar_t *tu_deferScriptMissileDetonation;

// 0061EF90  game_mp/g_scr_main_mp.cpp:8661 (1402DF410)
void GScr_Detonate(scr_entref_t entref)
{
	enum { MISSILE_DETONATE = 0x10 };  // descriptive: missile.flags, for its next think
	gentity_t *ent = GetEntity(entref);
	const WeaponDef *weapDef = bg_weaponVariantDefs[ent->s.weapon.weaponIdx]->weapDef;
	if (ent->s.eType != ET_MISSILE || !weapDef ||
	    (weapDef->weapType != WEAPTYPE_GRENADE && weapDef->weapType != WEAPTYPE_PROJECTILE))
	{
		Scr_ObjectError(SCRIPTINSTANCE_SERVER, "entity is not a grenade or projectile");
	}
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER))
	{
		gentity_t *attacker;
		if (Scr_GetType(SCRIPTINSTANCE_SERVER, 0) == VAR_UNDEFINED)
		{
			attacker = &g_entities[ENTITYNUM_WORLD];
		}
		else
		{
			attacker = Scr_GetEntity(0);
			if (!attacker->client)
				Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, "Entity is not a player");
		}
		ent->parent.setEnt(attacker);
	}
	if (tu_deferScriptMissileDetonation && Dvar_GetBool(tu_deferScriptMissileDetonation))
		ent->missile.flags |= MISSILE_DETONATE;
	else
		G_ExplodeMissile(ent);
}

// game_mp/g_utils_mp.cpp's G_EffectIndex (inlined): once the level has started only an effect it knows
static int G_EffectIndex(const char *name)
{
	enum { CS_EFFECTS = 0x636, MAX_EFFECTS = 196 };
	int create = level.initializing;
	if (create)
		return G_FindLowercaseConfigstringIndex(name, CS_EFFECTS, MAX_EFFECTS);
	if (!name || !*name)
		return 0;
	unsigned int stringValue = SL_FindLowercaseString(name);
	for (int i = 1; i < MAX_EFFECTS; ++i)
	{
		if (sv.configstrings[CS_EFFECTS + i] == scr_const._)
			break;
		if (sv.configstrings[CS_EFFECTS + i] == stringValue)
			return i;
	}
	SCR_ERROR(va("%s \"%s\" not precached", "effect", name));
	return 0;
}

// 00620070  game_mp/g_scr_main_mp.cpp:9281 (1402E09F0)
void Scr_LoadFX()
{
	const char *name = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	if (!I_strncmp(name, "fx/", 3))
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, "effect name should start after the 'fx' folder.");
	int index = G_EffectIndex(name);
	if (!index && !level.initializing)
	{
		SCR_ERROR("loadFx must be called before any wait statements in the level script, or on an already loaded "
		          "effect\n");
	}
	Scr_AddInt(SCRIPTINSTANCE_SERVER, index);
}

// 00620910  game_mp/g_scr_main_mp.cpp:9445 (1402E14F0): the forward direction is axis 0, the up direction axis 2
void Scr_SpawnFX()
{
	vec3_t axis[3] = {};
	int givenAxisCount = 0;
	int fxId = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	switch (Scr_GetNumParam(SCRIPTINSTANCE_SERVER))
	{
	case 4:
		Scr_GetVector(SCRIPTINSTANCE_SERVER, 3, axis[2]);
		if (Vec3Normalize(axis[2]) == 0.0f)
			Scr_FxParamError(3, "spawnFx called with (0 0 0) up direction", fxId);
		++givenAxisCount;
		[[fallthrough]];
	case 3:
		Scr_GetVector(SCRIPTINSTANCE_SERVER, 2, axis[0]);
		if (Vec3Normalize(axis[0]) == 0.0f)
			Scr_FxParamError(2, "spawnFx called with (0 0 0) forward direction", fxId);
		++givenAxisCount;
		break;
	}
	vec3_t origin;
	Scr_GetVector(SCRIPTINSTANCE_SERVER, 1, origin);
	gentity_t *ent = G_Spawn();
	ent->r.svFlags |= SVF_BROADCAST;
	ent->s.eType = ET_FX;
	ent->s.scale = static_cast<unsigned char>(fxId);
	vec3_t snapped;
	snapped.x = static_cast<float>(static_cast<int>(origin.x));
	snapped.y = static_cast<float>(static_cast<int>(origin.y));
	snapped.z = static_cast<float>(static_cast<int>(origin.z));
	G_SetOrigin(ent, snapped);
	Scr_SetFxAngles(givenAxisCount, axis, ent->s.lerp.apos.trBase);
	SV_LinkEntity(ent);
	Scr_AddEntity(ent);
}

// 00620D10  game_mp/g_scr_main_mp.cpp:9547 (1402E1890)
void ScrCmd_SpawnActor(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (ent->s.eType != ET_ACTOR_SPAWNER)
	{
		const char *targetname = ent->targetname ? SL_ConvertToString(ent->targetname) : "<unnamed>";
		SCR_ERROR(va("dospawn can only be called on actor spawners\nattempted to call dospawn on entity with name '%s' of "
		             "type '%s' at (%.0f %.0f %.0f)\n",
		             targetname, SL_ConvertToString(ent->classname), ent->currentOrigin.x, ent->currentOrigin.y,
		             ent->currentOrigin.z));
	}
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER))
		Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);  // forced or not: not looked at
	unsigned int targetname = 0;
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) > 1)
		targetname = Scr_GetConstString(SCRIPTINSTANCE_SERVER, 1);
	if (gentity_t *actor = SpawnActor(ent, targetname))
	{
		ent->spawner.timestamp = level.time;
		Scr_AddEntity(actor);
	}
}

extern const dvar_t *g_fogColorReadOnly;
extern const dvar_t *g_fogStartDistReadOnly;
extern const dvar_t *g_fogHalfDistReadOnly;

// 006215C0  game_mp/g_scr_main_mp.cpp:9826 (1402E2510)
void Scr_SetExponentialFog()
{
	float startDist = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0);
	if (startDist < 0.0f)
		SCR_ERROR("setExpFog: startDist must be greater or equal to 0");
	float halfwayDist = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 1);
	if (halfwayDist <= 0.0f)
		SCR_ERROR("setExpFog: halfwayDist must be greater than 0");
	float r = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 2);
	float g = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 3);
	float b = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 4);
	float time = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 5);
	Dvar_SetColor(g_fogColorReadOnly, r, g, b);
	Dvar_SetFloatFromSource(g_fogStartDistReadOnly, startDist, DVAR_SOURCE_INTERNAL);
	Dvar_SetFloatFromSource(g_fogHalfDistReadOnly, halfwayDist, DVAR_SOURCE_INTERNAL);
	Scr_SetFog("setExpFog", startDist, 1.0f / halfwayDist, 0.0f, 0.0f, r, g, b, time, 1.0f, 0.5f, 0.5f, 0.5f, 1.0f, 0.0f,
	           0.0f, 0.0f, 0.0f, 1.0f);
}

extern int store_matchRecordActive;                // name made up: s_matchRecorder's, tested before anything is recorded
extern unsigned char s_matchRecorderBuffer[];

// DW/MatchRecorder.cpp's MatchRecordSetPlayerStat (inlined)
static void MatchRecordSetPlayerStat(gclient_t *client, const char *statName, int statValue)
{
	if (!Com_SessionMode_IsMode(SESSIONMODE_ONLINE) || !store_matchRecordActive)
		return;
	ddlState_t playerState;
	ddlState_t statState;
	if (MatchRecord_SearchCreateForPlayer(client, &playerState) == -1 ||
	    !DDL_Lookup_MoveTo(&playerState, statName, &statState))
	{
		return;
	}
	DDL_SetUInt(&statState, statValue, s_matchRecorderBuffer);
}

// 00624650  game_mp/g_scr_main_mp.cpp:11991 (1402E7000)
void GScr_SetPlayerStatsForMatchRecording()
{
	gentity_t *ent = Scr_GetEntity(0);
	if (!ent)
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, "recordPlayerStats Error: param 0 is not an entity.");
	if (!ent->client)
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, "recordPlayerStats Error: param 0 is not an player.");
	const char *statName = Scr_GetString(SCRIPTINSTANCE_SERVER, 1);
	if (!statName)
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 1, "recordPlayerStats Error: param 1 is not a string.");
	int statValue = Scr_GetInt(SCRIPTINSTANCE_SERVER, 2);
	MatchRecordSetPlayerStat(ent->client, statName, statValue);
}

extern ddlState_t s_ddlStateRestrictedItems;
extern unsigned char s_currentGametypeSettings[];
extern const dvar_t *tu11_AddMapPackFlagsUserInfo;
// name made up: the downloadable content packs, by an item's dlcIndex; the flag a player who has it carries
struct ContentPackInfo
{
	unsigned int flags;
	unsigned char unknown4[0x98 - 4];
};
extern ContentPackInfo store_contentPacks[];

// 00624C20  game_mp/g_scr_main_mp.cpp:12362 (1402E79F0): switched off by the game type's settings, or from a map pack
// the player doesn't have
bool ItemRestricted(int clientNum, int itemIndex)
{
	// Com_GametypeSettings_IsItemIndexRestricted
	ddlState_t state;
	if (DDL_MoveTo(&s_ddlStateRestrictedItems, &state, 1, va("%d", itemIndex)) &&
	    DDL_GetUInt(&state, s_currentGametypeSettings))
	{
		return true;
	}
	if (!tu11_AddMapPackFlagsUserInfo || !Dvar_GetBool(tu11_AddMapPackFlagsUserInfo))
		return false;
	const itemInfo_t *itemInfo = BG_UnlockablesGetItemInfo(itemIndex);
	if (!itemInfo || !itemInfo->dlcIndex)
		return false;
	return !(svs.clients[clientNum].dlcMask & store_contentPacks[itemInfo->dlcIndex].flags) &&
	       !(svs.clients[clientNum].doubleXPGroupMask & 0x8000);
}

// 00624E60  game_mp/g_scr_main_mp.cpp:12450 (1402E7FA0): only the player's own classes have bonus cards
void GScr_IsBonusCardActive(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	int clientNum = ent->s.number;
	if (SV_IsTestClient(clientNum))
	{
		Scr_AddInt(SCRIPTINSTANCE_SERVER, 0);
		return;
	}
	unsigned int bonusCard = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	unsigned int loadoutClass = Scr_GetInt(SCRIPTINSTANCE_SERVER, 1);
	if (bonusCard > 7)
	{
		SCR_ERROR("AddBonusCardStat: Invalid bonuscard.");
		return;
	}
	if (loadoutClass > 14)
	{
		SCR_ERROR("AddBonusCardStat: Invalid loadoutClass.");
		return;
	}
	Scr_AddInt(SCRIPTINSTANCE_SERVER,
	           loadoutClass < 10 && (svs.clients[clientNum].bonusCardsActive[loadoutClass] & 1 << bonusCard) != 0);
}

// 006254D0  game_mp/g_scr_main_mp.cpp:12727 (1402E8A70): the perks in the three perk slots, then those a "greed" bonus
// card gives a second of
void GScr_GetLoadoutPerks(scr_entref_t entref)
{
	enum { LOADOUTSLOT_SPECIALTY1 = 21, NUM_SPECIALTIES = 3, BONUSCARD_PERK_1_GREED = 3 };
	gentity_t *ent = GetEntity(entref);
	if (!ent->client)
		SCR_ERROR("getloadoutperks: entity must be a player entity");
	int loadoutClass = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	Scr_MakeArray(SCRIPTINSTANCE_SERVER);
	for (int slot = LOADOUTSLOT_SPECIALTY1; slot < LOADOUTSLOT_SPECIALTY1 + 2 * NUM_SPECIALTIES; ++slot)
	{
		CACRoot cacRoot = Scr_GetCACRoot(ent, static_cast<loadoutClass_t>(loadoutClass));
		int clientNum = ent->s.number;
		int itemIndex = BG_UnlockablesGetLoadoutItem(cacRoot, loadoutClass, slot);
		if (loadoutClass < 10 && ItemRestricted(clientNum, itemIndex))
			itemIndex = -1;
		if (slot >= LOADOUTSLOT_SPECIALTY1 + NUM_SPECIALTIES)
		{
			int specialty = (slot - LOADOUTSLOT_SPECIALTY1) % NUM_SPECIALTIES;
			int bonusCardItem = BG_UnlockablesGetItemIndexFromRef(va("bonuscard_perk_%d_greed", specialty + 1));
			if (!IsBonusCardItemActive(ent->s.number, bonusCardItem, loadoutClass, BONUSCARD_PERK_1_GREED + specialty))
				continue;
		}
		if (itemIndex == -1)
			continue;
		const char *itemRef = BG_UnlockablesGetColStringForItemIndex(itemIndex, 4);
		if (!itemRef)
			continue;
		const itemInfo_t &itemInfo = s_unlockableItems.itemTable[itemIndex];
		if (itemInfo.isNullItem || !itemInfo.isValid)
			continue;
		char perks[1024];
		I_strncpyz(perks, itemRef, sizeof(perks));
		for (const char *perk = strtok(perks, "|"); perk; perk = strtok(nullptr, "|"))
		{
			Scr_AddString(SCRIPTINSTANCE_SERVER, perk);
			Scr_AddArray(SCRIPTINSTANCE_SERVER);
		}
	}
}

// 00625980  game_mp/g_scr_main_mp.cpp:13454 (1402E9480)
void GScr_SetPerkForTrigger(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (!IsUsableTrigger(ent))
		UsableTriggerError("setperkfortrigger: trigger entity must be of type %s, %s, %s, %s or %s");
	const char *perkName = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	unsigned int perkIndex = BG_GetPerkIndexForName(perkName);
	if (perkIndex > 0xFF)
	{
		SCR_ERROR(va("setperkfortrigger: perk index '%d' is out of bounds for perk '%s'", perkIndex, perkName));
	}
	ent->trigger.perk = static_cast<unsigned char>(perkIndex);
}

// 00625AF0  game_mp/g_scr_main_mp.cpp:13514 (1402E9700)
void GScr_ClientClaimTrigger(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (!ent->client)
		SCR_ERROR("clientclaimtrigger: claimer must be a client.");
	gentity_t *trigger = Scr_GetEntity(0);
	if (!IsUsableTrigger(trigger))
		UsableTriggerError("clientclaimtrigger: trigger entity must be of type %s or %s or %s or %s or %s");
	if (trigger->trigger.singleUserEntIndex == ENTITYNUM_NONE ||
	    trigger->trigger.singleUserEntIndex == ent->client->ps.clientNum)
	{
		trigger->trigger.singleUserEntIndex = ent->client->ps.clientNum;
	}
}

// 00625C10  game_mp/g_scr_main_mp.cpp:13546 (1402E98F0)
void GScr_ClientReleaseTrigger(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (!ent->client)
		SCR_ERROR("clientreleasetrigger: releaser must be a client.");
	gentity_t *trigger = Scr_GetEntity(0);
	if (!IsUsableTrigger(trigger))
		UsableTriggerError("clientreleasetrigger: trigger entity must be of type %s or %s or %s or %s or %s");
	if (trigger->trigger.singleUserEntIndex == ent->client->ps.clientNum)
		trigger->trigger.singleUserEntIndex = ENTITYNUM_NONE;
}

// 00625EB0  game_mp/g_scr_main_mp.cpp:13679 (1402E9E20)
void ScrCmd_SetSlowMotion()
{
	enum { CS_SLOWMOTION = 14, SLOWMOTION_LEAD = 150 };  // names made up
	if (!Scr_GetNumParam(SCRIPTINSTANCE_SERVER))
		SCR_ERROR("SetSlowMotion requires at least 1 parameter.");
	float endTimescale = 1.0f;
	int deltaMsec = 1000;
	float startTimescale = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0);
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) > 1)
		endTimescale = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 1);
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) > 2)
		deltaMsec = static_cast<int>(Scr_GetFloat(SCRIPTINSTANCE_SERVER, 2) * 1000.0f);
	SV_SetConfigstring(CS_SLOWMOTION, va("%i %i %g %g", level.time, deltaMsec, startTimescale, endTimescale));
	if (!Com_IsDedicatedServer())
		return;
	int delayMsec = 0;
	if (startTimescale > endTimescale)
		delayMsec = deltaMsec < SLOWMOTION_LEAD ? deltaMsec : SLOWMOTION_LEAD;
	Com_SetSlowMotion(startTimescale, endTimescale, deltaMsec - delayMsec);  // Com_SetSlowMotionDelayed
	g_slowmoCommon.delayMsec = delayMsec;
	for (int i = 0; i < svs.clientCount; ++i)
		svs.clients[i].nextSnapshotTime = svs.time - 1;
}

// 006268F0  game_mp/g_scr_main_mp.cpp:14126 (1402EAC30)
void GScr_MagicGrenade(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (!ent->client)
		SCR_ERROR("MagicGrenade() can only be called on players");
	const char *weaponName = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	Weapon weapon = BG_GetWeaponForFullName(weaponName, G_GetWeaponForName_Internal);
	if (!weapon.weaponData || !weapon.weaponIdx)
		SCR_ERROR(va("MagicGrenade() called with unknown weapon name %s\n", weaponName));
	const WeaponDef *weapDef = bg_weaponVariantDefs[weapon.weaponIdx]->weapDef;
	if (weapDef->weapType != WEAPTYPE_GRENADE)
		SCR_ERROR("MagicGrenade() only works with grenade-type weapons.\n");
	vec3_t origin;
	vec3_t velocity;
	Scr_GetVector(SCRIPTINSTANCE_SERVER, 1, origin);
	Scr_GetVector(SCRIPTINSTANCE_SERVER, 2, velocity);
	Scr_AddEntity(G_FireGrenade(ent, origin, velocity, weapon, 0, 1, weapDef->fuseTime));
}

// 00627020  game_mp/g_scr_main_mp.cpp:14518 (1402EB6D0)
void GScr_SetBlur(scr_entref_t entref)
{
	float blur = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0);
	float time = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 1);
	if (time < 0.0f)
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 1, "Time must be positive");
	int milliseconds = static_cast<int>(time * 1000.0f);
	if (blur < 0.0f)
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, "Blur value must be greater than 0");
	ClientNum_t clientNum = EffectClientNum(entref, "setblur() called on an invalid client entity.\n");
	SV_GameSendServerCommand(clientNum, SV_CMD_RELIABLE, va("%c %i %f %i %i", '(', milliseconds, blur, 0, 1));
}

// 00627530  game_mp/g_scr_main_mp.cpp:14896 (1402EC170)
void ScrCmd_ItemWeaponSetAmmo(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (ent->s.eType != ET_ITEM)
		SCR_ERROR("Entity is not an item.");
	int clipAmmo = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	if (clipAmmo < 0)
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, "Ammo count must not be negative");
	int ammo = Scr_GetInt(SCRIPTINSTANCE_SERVER, 1);
	if (ammo < 0)
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 1, "Ammo count must not be negative");
	int altIndex = 0;
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) > 2)
	{
		altIndex = Scr_GetInt(SCRIPTINSTANCE_SERVER, 2);
		if (altIndex < 0 || altIndex > 1)
			Scr_ParamError(SCRIPTINSTANCE_SERVER, 2, va("Value out of range.  Allowed values: 0 to %i", 2));
	}
	auto &item = ent->item[altIndex];
	if (!item.weapon.weaponData || !item.weapon.weaponIdx)
		return;
	int clipSize = BG_GetClipSize(item.weapon);
	item.ammoCount = ammo;
	item.clipAmmoCount = clipAmmo < clipSize ? clipAmmo : clipSize;
}

// game_mp/g_spawnsystem_mp.cpp: the spawn points, and each team's best ones first
struct SortedPointArray
{
	int spawnPointsByIndex[200];
	int count;
	int unknown324;
};
struct SpawnPoint
{
	unsigned char unknown0[0x54];
	int entNum;
	unsigned char unknown58[0xC0 - 0x58];
};
struct SpawnSystem_t
{
	SortedPointArray sortedTeamSpawnPoints[9];
	SpawnPoint spawnPoints[200];
	// spawnPointCount ..: not read here
};
static_assert(__builtin_offsetof(SpawnSystem_t, spawnPoints) == 0x1C68, "SpawnSystem_t.spawnPoints");
static_assert(sizeof(SpawnPoint) == 0xC0, "SpawnPoint");
extern SpawnSystem_t spawnSystem;

// 00627FD0  game_mp/g_scr_main_mp.cpp:15513 (1402ED260): the point chosen, in an array
void GScr_GetSortedSpawnPoints()
{
	int pointTeam = Scr_GetTeam(SCRIPTINSTANCE_SERVER, 0);
	int influencerTeam = Scr_GetTeam(SCRIPTINSTANCE_SERVER, 1);
	bool useAll = false;
	int maxPoints = Scr_GetInt(SCRIPTINSTANCE_SERVER, 2);
	gentity_t *ent = nullptr;
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) > 3)
	{
		ent = Scr_GetEntity(3);
		if (!ent->client)
			Scr_ParamError(SCRIPTINSTANCE_SERVER, 3, va("getsortedspawnpoints: Entity must be a player"));
		if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) == 5)
			useAll = Scr_GetInt(SCRIPTINSTANCE_SERVER, 4) == 1;
	}
	int index = SpawnSystem_UpdateSpawnPointsForPlayer(ent, pointTeam, influencerTeam, maxPoints, useAll);
	Scr_MakeArray(SCRIPTINSTANCE_SERVER);
	int point = spawnSystem.sortedTeamSpawnPoints[pointTeam].spawnPointsByIndex[index];
	Scr_AddEntity(&level.gentities[spawnSystem.spawnPoints[point].entNum]);
	Scr_AddArray(SCRIPTINSTANCE_SERVER);
}

// game_mp/g_scr_main_mp.cpp: a networked field scripts have registered (bg_clientfields.h)
struct clientField_s
{
	unsigned char unknown0[0x1C];
	unsigned int fieldOffset;
	unsigned int fieldType;  // 0 int, 1 float
	float floatMin;
	float floatMax;
	unsigned int accessMask;
	unsigned char unknown30[0x38 - 0x30];
	unsigned char bitOffset;
	unsigned int numBits;
	unsigned int version;
};
static_assert(sizeof(clientField_s) == 0x44 && __builtin_offsetof(clientField_s, numBits) == 0x3C, "clientField_s");
clientField_s *BG_GetClientField(int system, const char *fieldName);
float BG_GetClientFieldFloatVal(int system, const char *fieldName, void *data);
enum { CLIENTFIELD_SET_PLAYERSTATE = 5 };  // name made up

// 0040F490  bgame/bg_clientfields.cpp:784 (inlined): the highest value it lets through is one too many for the field
// and sets the bit after it, as in the server
static void BG_SetClientFieldIntVal(clientField_s *field, void *data, int value)
{
	int limit = 1 << (field->numBits & 31);
	if (value >= limit)
		value = limit;
	if (value <= 0)
		value = 0;
	unsigned int *bits = reinterpret_cast<unsigned int *>(static_cast<unsigned char *>(data) + field->fieldOffset);
	*bits = (*bits & ~field->accessMask) | static_cast<unsigned int>(value) << (field->bitOffset & 31);
}

// 0040F620  bgame/bg_clientfields.cpp:848 (inlined)
static void BG_SetClientFieldFloatVal(clientField_s *field, void *data, float value)
{
	float steps = static_cast<float>((1 << (field->numBits & 31)) - 1);
	int limit = static_cast<int>(steps);
	int step = static_cast<int>(steps / (field->floatMax - field->floatMin) * (value - field->floatMin) + 0.5f);
	if (step >= limit)
		step = limit;
	if (step <= 0)
		step = 0;
	unsigned int *bits = reinterpret_cast<unsigned int *>(static_cast<unsigned char *>(data) + field->fieldOffset);
	*bits = (*bits & ~field->accessMask) | static_cast<unsigned int>(step) << (field->bitOffset & 31);
}

// 0062AFA0  game_mp/g_scr_main_mp.cpp:17560 (1402F1630)
void GScr_CodeSetClientField()
{
	int fieldSet = -1;
	void *data = nullptr;
	gentity_t *ent = GetEntity(Scr_GetEntityRef(SCRIPTINSTANCE_SERVER, 0));
	if (!ent)
	{
		SCR_ERROR("Entity does not exist.");
		return;
	}
	if (ent->s.eType == ET_GENERAL)
		return;
	GScr_GetFieldSetForEntityType(ent, &fieldSet, &data);
	if (fieldSet == -1)
	{
		SCR_ERROR("Unknown client field set.");
		return;
	}
	clientField_s *field = BG_GetClientField(fieldSet, Scr_GetString(SCRIPTINSTANCE_SERVER, 1));
	if (!field)
	{
		SCR_ERROR("Client field does not exist.");
		return;
	}
	if (field->fieldType == 0)
		BG_SetClientFieldIntVal(field, data, Scr_GetInt(SCRIPTINSTANCE_SERVER, 2));
	else if (field->fieldType == 1)
		BG_SetClientFieldFloatVal(field, data, Scr_GetFloat(SCRIPTINSTANCE_SERVER, 2));
}

// 0062B0A0  game_mp/g_scr_main_mp.cpp:17617 (1402F1810)
void GScr_CodeSetPlayerStateClientField()
{
	gentity_t *ent = GetEntity(Scr_GetEntityRef(SCRIPTINSTANCE_SERVER, 0));
	if (ent->s.eType != ET_PLAYER && (ent->s.eType != ET_PLAYER_INVISIBLE || !ent->client))
		SCR_ERROR("GScr_CodeSetPlayerStateClientField: must be called on a player.");
	clientField_s *field = BG_GetClientField(CLIENTFIELD_SET_PLAYERSTATE, Scr_GetString(SCRIPTINSTANCE_SERVER, 1));
	if (field->fieldType == 0)
		BG_SetClientFieldIntVal(field, ent->client, Scr_GetInt(SCRIPTINSTANCE_SERVER, 2));
	else if (field->fieldType == 1)
		BG_SetClientFieldFloatVal(field, ent->client, Scr_GetFloat(SCRIPTINSTANCE_SERVER, 2));
}

// 0062B2A0  game_mp/g_scr_main_mp.cpp:17727 (1402F1C60)
void GScr_CodeGetPlayerStateClientField()
{
	gentity_t *ent = GetEntity(Scr_GetEntityRef(SCRIPTINSTANCE_SERVER, 0));
	if (ent->s.eType != ET_PLAYER && (ent->s.eType != ET_PLAYER_INVISIBLE || !ent->client))
		SCR_ERROR("GScr_CodeGetPlayerStateClientField: must be called on a player.");
	const char *fieldName = Scr_GetString(SCRIPTINSTANCE_SERVER, 1);
	clientField_s *field = BG_GetClientField(CLIENTFIELD_SET_PLAYERSTATE, fieldName);
	if (field->fieldType == 0)
	{
		// BG_GetClientFieldIntVal
		const unsigned char *data = reinterpret_cast<const unsigned char *>(ent->client);
		field = BG_GetClientField(CLIENTFIELD_SET_PLAYERSTATE, fieldName);
		unsigned int bits = *reinterpret_cast<const unsigned int *>(data + field->fieldOffset);
		Scr_AddInt(SCRIPTINSTANCE_SERVER, (bits & field->accessMask) >> (field->bitOffset & 31));
	}
	else if (field->fieldType == 1)
	{
		Scr_AddFloat(SCRIPTINSTANCE_SERVER, BG_GetClientFieldFloatVal(CLIENTFIELD_SET_PLAYERSTATE, fieldName, ent->client));
	}
}

extern const dvar_t *r_zombieNameAllowFriendsList;
extern const dvar_t *r_zombieNameAllowDevList;
extern int store_zombieNameIndex;  // name made up: SV_ZombieNameRandom's nameIndex, -1 before the first

// 005B3860  game_mp/bot.cpp:1842 (inlined): the next of the 11 names, from one chosen at random on
static void SV_ZombieNameRandom()
{
	if (store_zombieNameIndex == -1)
	{
		store_zombieNameIndex = irand(0, 11);
		return;
	}
	if (static_cast<unsigned int>(++store_zombieNameIndex) >= 11)
		store_zombieNameIndex = 0;
}

// 0062B6F0  game_mp/g_scr_main_mp.cpp:18442 (1402F2310): the name chosen isn't used here
void GScr_SetZombieName(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (!ent->actor)
	{
		SCR_ERROR(va("SetZombieName must be called on an AI, not on a '%s'", SL_ConvertToString(ent->classname)));
	}
	Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	char friendName[16];
	if (Dvar_GetBool(r_zombieNameAllowFriendsList) &&
	    SV_ZombieNameRandomFriend(Com_LocalClient_GetControllerIndex(Com_LocalClients_GetPrimary()), friendName))
	{
		return;
	}
	if (Dvar_GetBool(r_zombieNameAllowDevList))
		SV_ZombieNameRandom();
}


// 00643CE0  game_mp/g_utils_mp.cpp:2041 (inlined)
static void G_AddEvent(gentity_t *ent, int event, unsigned int eventParm)
{
	if (ent->client)
	{
		playerState_s *ps = &ent->client->ps;  // BG_AddUnpredictableEventToPlayerstate
		ps->unpredictableEvents[ps->unpredictableEventSequence & 3] = event;
		ps->unpredictableEventParms[ps->unpredictableEventSequence & 3] = eventParm;
		ps->unpredictableEventSequence = static_cast<unsigned char>(ps->unpredictableEventSequence + 1);
	}
	else
	{
		// BG_AddEntityStateEvent
		ent->s.events[ent->s.eventSequence & 3] = static_cast<unsigned char>(event);
		ent->s.eventParms[ent->s.eventSequence & 3] = eventParm;
		ent->s.eventSequence = static_cast<unsigned char>(ent->s.eventSequence + 1);
	}
	ent->eventTime = level.time;
	ent->sharedEventTime = level.time;
}

// 00616250  game_mp/g_scr_main_mp.cpp:1917 (1402D1DE0): the pieces to blow off, each 0 to 7, and how, in one event
void GScr_GibEnt(scr_entref_t entref)
{
	enum { EV_GIB = 0xE9, GIB_UP = 0x100, GIB_LIVEUPDATE = 0x200 };  // descriptive
	gentity_t *ent = GetEntity(entref);
	unsigned int params = 0;
	unsigned int how = Scr_GetConstString(SCRIPTINSTANCE_SERVER, 0);
	if (how == scr_const.up)
		params = GIB_UP;
	else if (how == scr_const.liveupdate)
		params = GIB_LIVEUPDATE;
	if (Scr_GetPointerType(SCRIPTINSTANCE_SERVER, 1) != VAR_ARRAY)
	{
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 1,
		               va("Parameter (%s) must be an array", Scr_GetTypeName(SCRIPTINSTANCE_SERVER, 1)));
	}
	unsigned int array = Scr_GetObject(SCRIPTINSTANCE_SERVER, 1);
	int member = 0;
	for (unsigned int id = gScrVarGlob[SCRIPTINSTANCE_SERVER].objectVariableChildren[array].firstChild; id;
	     id = gScrVarGlob[SCRIPTINSTANCE_SERVER].childVariableValue[id].nextSibling)
	{
		const ChildVariableValue *value = &gScrVarGlob[SCRIPTINSTANCE_SERVER].childVariableValue[id];
		if (value->type != VAR_INTEGER)
		{
			SCR_ERROR(va("Array passed to gib contained member [%i] - valid types are int.", member));
		}
		else
		{
			if (value->u.value > 7)
			{
				SCR_ERROR("Gib tag array passed to 'Gib' contains value out of range 0 -> 7");
				return;
			}
			params |= 1 << value->u.value;
		}
		++member;
	}
	G_AddEvent(ent, EV_GIB, params);
}

// 00627E20  game_mp/g_scr_main_mp.cpp:15462 (1402ED120)
void GScr_AddSpawnPoints()
{
	enum { MAX_SPAWN_POINTS = 200, VAR_ENTITY_NUMBER_MASK = 0x3FFF };
	int team = Scr_GetTeam(SCRIPTINSTANCE_SERVER, 0);
	unsigned int array = Scr_GetObject(SCRIPTINSTANCE_SERVER, 1);
	int size = GetArraySize(SCRIPTINSTANCE_SERVER, array);
	for (int i = 0; i < size; ++i)
	{
		const ChildVariableValue *value =
		    &gScrVarGlob[SCRIPTINSTANCE_SERVER].childVariableValue[GetArrayVariable(SCRIPTINSTANCE_SERVER, array, i)];
		const ObjectVariableValue *object = &gScrVarGlob[SCRIPTINSTANCE_SERVER].objectVariableValue[value->u.value];
		if (value->type != VAR_POINTER || (object->w.typeAndData & VAR_MASK) != VAR_ENTITY)
		{
			Scr_ParamError(SCRIPTINSTANCE_SERVER, 1, va("contents of spawnpoints array must be entities"));
			break;
		}
		if (!SpawnSystem_AddPoint(team, &g_entities[object->u.f.next & VAR_ENTITY_NUMBER_MASK]))
			SCR_ERROR(va("Adding to many spawn points to spawnpoint system.  Max: %i\n", MAX_SPAWN_POINTS));
	}
	SpawnSystem_SortPoints();
}

// 00628120  game_mp/g_scr_main_mp.cpp:15587 (1402ED3F0). What the check at the crouched height finds is lost: only a
// point visible standing gives true (the same in the server's SpawnSystem_IsSpawnPointVisible 00639650)
void GScr_IsSpawnPointVisible()
{
	vec3_t point;
	vec3_t angles;
	Scr_GetVector(SCRIPTINSTANCE_SERVER, 0, point);
	Scr_GetVector(SCRIPTINSTANCE_SERVER, 1, angles);
	int team = Scr_GetTeam(SCRIPTINSTANCE_SERVER, 2);
	gentity_t *ignoreEntity = Scr_GetEntity(3);
	if (!ignoreEntity)
		SCR_ERROR("USAGE: isspawnpointvisible() ignore player is not a valid entity\n");
	int teamsMask = 1 << (team & 31);
	bool visible = SpawnSystem_IsSpawnPointVisible(point, angles, teamsMask, ignoreEntity, false, nullptr, nullptr);
	if (!visible)
		SpawnSystem_IsSpawnPointVisible(point, angles, teamsMask, ignoreEntity, true, nullptr, nullptr);
	Scr_AddBool(SCRIPTINSTANCE_SERVER, visible);
}

// qcommon/dobj_management.cpp: the models entities are drawn with; which one an entity has, 0 for none
extern "C" unsigned char objBuf[];  // DObj, 0x90 bytes each
extern short serverObjMap[MAX_GENTITIES];
static const unsigned char *Com_GetServerDObj(int entnum)
{
	return serverObjMap[entnum] ? &objBuf[0x90 * serverObjMap[entnum]] : nullptr;
}

// 006227E0  game_mp/g_scr_main_mp.cpp:10524 (1402E3D10): where the entity's tag is now, kept for the next request
int GScr_UpdateTagInternal(gentity_t *ent, unsigned int tagName, cached_tag_mat_t *cachedTag)
{
	enum { CS_MODELS = 0x436 };
	if (ent->s.number == cachedTag->entnum && level.time == cachedTag->time && tagName == cachedTag->name)
		return 1;
	if (!Com_GetServerDObj(ent->s.number))
	{
		Scr_ObjectError(SCRIPTINSTANCE_SERVER,
		                va("entity has no model defined (classname '%s')", SL_ConvertToString(ent->classname)));
		return 0;
	}
	if (!G_DObjGetWorldTagMatrix(ent, tagName, cachedTag->tagMat))
	{
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0,
		               va("tag '%s' does not exist in model '%s' (or any attached submodels)", SL_ConvertToString(tagName),
		                  SL_ConvertToString(sv.configstrings[CS_MODELS + ent->model])));
		return 0;
	}
	cachedTag->entnum = ent->s.number;
	cachedTag->time = level.time;
	Scr_SetString(&cachedTag->name, tagName);
	return 1;
}

extern "C" double atof(const char *string);
extern "C" void __libm_sse2_sincosf_();  // the C runtime's: the angle in xmm0; the sine in its lane 0, the cosine in 1

// 00626070  game_mp/g_scr_main_mp.cpp:13755 (1402E9FF0): the map's image, with its corners and their distances along
// the level's north
void GScr_SetMiniMap()
{
	enum { CS_NORTHYAW = 0x422, CS_MINIMAP = 0x423 };
	const char *material = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	vec2_t upperLeft;
	vec2_t lowerRight;
	upperLeft.x = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 1);
	upperLeft.y = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 2);
	lowerRight.x = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 3);
	lowerRight.y = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 4);
	char northYawString[32];
	SV_GetConfigstring(CS_NORTHYAW, northYawString, sizeof(northYawString));
	float northYaw = static_cast<float>(atof(northYawString)) * 0.017453292f;
	float sine;
	float cosine;
	// called by hand, for the registers its private convention leaves alone
	__asm__ volatile("movss %2, %%xmm0\n\t"
	                 "callq *%3\n\t"
	                 "movss %%xmm0, %0\n\t"
	                 "shufps $1, %%xmm0, %%xmm0\n\t"
	                 "movss %%xmm0, %1"
	                 : "=m"(sine), "=m"(cosine)
	                 : "m"(northYaw), "r"(&__libm_sse2_sincosf_)
	                 : "rax", "rcx", "rdx", "r8", "r9", "r10", "r11", "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5",
	                   "memory");
	level.compassMapWorldSize.x = sine * (lowerRight.x - upperLeft.x) - cosine * (lowerRight.y - upperLeft.y);
	level.compassMapWorldSize.y = -(cosine * (lowerRight.x - upperLeft.x)) - sine * (lowerRight.y - upperLeft.y);
	if (level.compassMapWorldSize.x < 0.0f || level.compassMapWorldSize.y < 0.0f)
	{
		SCR_ERROR("lower-right X and Y coordinates must be both south and east of upper-left X and Y coordinates in terms of "
		          "the northyaw");
	}
	level.compassMapUpperLeft = upperLeft;
	SV_SetConfigstring(CS_MINIMAP, va("\"%s\" %f %f %f %f", material, upperLeft.x, upperLeft.y, lowerRight.x, lowerRight.y));
}

long Scr_GetArrayValues_Vector(long paramnum, long array, vec3_t *vectors, long maxVectors, const char *context);
extern "C" void qsort(void *base, unsigned __int64 count, unsigned __int64 size, int (*compare)(const void *, const void *));

// 007EB260  physics/phys_main.cpp (1402EFED0): a scored spawn point is a vector whose y is the score
int sort_scored_spawn_point_vectors_ascending(const void *a, const void *b)
{
	float score = static_cast<const vec3_t *>(a)->y;
	float otherScore = static_cast<const vec3_t *>(b)->y;
	if (score > otherScore)
		return 1;
	return score >= otherScore ? 0 : -1;
}

// 0062A0B0  game_mp/g_scr_main_mp.cpp:16470 (1402EFEF0)
void GScr_QSortScoredSpawnPointArrayAscending()
{
	vec3_t points[256];
	if (Scr_GetPointerType(SCRIPTINSTANCE_SERVER, 0) != VAR_ARRAY)
	{
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0,
		               va("Parameter '%s' must be an array", Scr_GetTypeName(SCRIPTINSTANCE_SERVER, 0)));
		return;
	}
	long count = Scr_GetArrayValues_Vector(0, Scr_GetObject(SCRIPTINSTANCE_SERVER, 0), points, 256, "scored spawn points");
	Scr_MakeArray(SCRIPTINSTANCE_SERVER);
	if (count <= 0)
		return;
	qsort(points, count, sizeof(points[0]), sort_scored_spawn_point_vectors_ascending);
	for (long i = 0; i < count; ++i)
	{
		Scr_AddVector(SCRIPTINSTANCE_SERVER, points[i]);
		Scr_AddArray(SCRIPTINSTANCE_SERVER);
	}
}
#endif
