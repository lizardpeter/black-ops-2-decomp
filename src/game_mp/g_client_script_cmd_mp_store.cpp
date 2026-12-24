// game_mp/g_client_script_cmd_mp.cpp, Store build: players' script commands, the bots' included. Each comment gives the
// server's address and the Store MP's.
#define T6_SOURCE "game_mp/g_client_script_cmd_mp.cpp"
#ifdef T6_STORE
#include "bgame/bg_pmove_store.h"
#include "bgame/bg_unlockables_store.h"
#include "bgame/bg_weapons_store.h"
#include "game/g_script_args_store.h"
#include "t6_static.h"

#include <string.h>

void ClientSpawn(gentity_t *ent, const vec3_t &spawn_origin, const vec3_t &spawn_angles);
gentity_t *Drop_Weapon(gentity_t *ent, Weapon weapon, unsigned char weaponModel, unsigned int tag);
gentity_t *Drop_Item(gentity_t *ent, Weapon item, float angle, int novelocity);
void GScr_AddEntity(gentity_t *ent);
void SV_DropClient(client_t *drop, const char *reason, bool tellThem);
int SV_GetGuid(ClientNum_t clientNum);
Weapon BG_FindWeaponForName(const char *name);
void MatchRecordSpawn(gclient_t *client);
void MatchRecorder_RecordKillstreakEvent(gclient_t *client, int killstreak);
void MatchRecorder_RecordKillstreakEndEvent(gclient_t *client, int killstreak);
void MatchRecorder_RecordGameEvent(gclient_t *client, const char *eventName);
void MatchRecorder_RecordScoreEvent(gclient_t *client, const char *eventName);
void Bot_GoalFailed(bot_t *bot, bot_goal_t *goal);
void Bot_FreePath(bot_t *bot);
void Path_Clear(path_t *pPath);
bot_goal_t *Bot_GetCurrentGoal(bot_t *bot);
bool G_BotGoalAdd(const client_t *cl, const vec3_t &goalPos, pathnode_t *goalNode, float radius, int priority,
                  unsigned short notify);
bool Bot_ProjectileTry(bot_t *bot, const vec3_t &target, Weapon weapon, vec3_t &dir);
int BG_WeaponAmmo(const playerState_s *ps, Weapon weapon);
void BG_EvaluateTrajectory(const trajectory_t *tr, int atTime, vec3_t &result);
bool GamerProfile_IsValidProfileVariable(const char *settingName);
int GScr_GetScriptMenuIndex(const char *menu);
void G_SelectWeapon(ClientNum_t clientNum, Weapon weapon);
extern const dvar_t *bot_AllowGrenades;
extern const dvar_t *com_maxclients;
struct bot_threat_t
{
	gentity_t *ent;
	float dot;
	float distSq;
};
int Bot_GetThreats(const bot_t *bot, float fov, bot_threat_t *threatList, int maxCount);
bool G_BotSightTrace(const client_t *cl, const gentity_t *ent, const vec3_t &point);
// the Store added the last argument
void G_GetPlayerBodyViewOrigin(const playerState_s *ps, vec3_t &origin, int unknown);
enum dvar_cmd_t : int;  // which of the client dvars scripts may set
pathnode_t *Scr_GetPathnode(scriptInstance_t inst, unsigned int index);
// name made up: _snprintf with the old C runtime's ending, no terminator when the text fills the buffer
extern "C" int _snprintf_legacy(char *buffer, size_t count, const char *format, ...);
extern const dvar_t *sv_running;
int BG_UnlockablesGetClassIndexFromName(const char *className);
CACRoot Scr_GetCACRoot(gentity_t *ent, loadoutClass_t customClass);

enum
{
	// playerState_s.weaponstate (weaponstate_t)
	WEAPON_OFFHAND_PREPARE = 0x16,
	WEAPON_OFFHAND_HOLD = 0x17,
	WEAPON_OFFHAND_DETONATE = 0x18,
	WEAPON_OFFHAND = 0x1A,

	EF2_LINKED_TO_MISSILE = 0x10000000,  // LerpEntityState.eFlags2; descriptive

	SESS_STATE_PLAYING = 0,
	CON_CONNECTED = 2,

	OFFHAND_CLASS_FRAG_GRENADE = 1,
	OFFHAND_CLASS_FLASH_GRENADE = 3,
	OFFHAND_CLASS_GEAR = 4,
	OFFHAND_SLOT_LETHAL_GRENADE = 1,
	OFFHAND_SLOT_TACTICAL_GRENADE = 2,
	PLAYER_OFFHAND_PRIMARY_FRAG = 0,
	PLAYER_OFFHAND_PRIMARY_GEAR = 1,
	PLAYER_OFFHAND_SECONDARY_SMOKE = 0,
	PLAYER_OFFHAND_SECONDARY_FLASH = 1,

	// bot_t.flags; descriptive, from the commands that set them
	BOT_ALLOW_ADS = 0x1,
	BOT_ALLOW_ATTACK = 0x2,
	BOT_MELEE = 0x4,
	BOT_LOOK_AT = 0x80,
	BOT_ATTACK = 0x1000,
	BOT_ATTACK_RIGHT = 0x2000,
	BOT_ATTACK_LEFT = 0x4000,
	BOT_DTP = 0x8000,

	MAX_RANK = 256,
	MAX_SPREAD_OVERRIDE = 64,
	MAX_SPRINT_SECONDS = 16383,
	MAX_HELD_WEAPON_MODELS = 16,
};

// name made up: the check each of these commands starts with
static gentity_t *GetCommandPlayer(scr_entref_t entref)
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

// name made up: the client of the bot the command is called on, nullptr after an error for a player who isn't one
static client_t *GetCommandBot(scr_entref_t entref, const char *error)
{
	gentity_t *ent = GetCommandPlayer(entref);
	client_t *cl = &svs.clients[ent->s.number];
	if (cl->bIsTestClient)
		return cl;
	SCR_ERROR(va(error, ent->client->name));
	return nullptr;
}
#define BOT_ERROR(command) "Illegal call to " command "(). Player '%s' is not a bot."

// 0041D8B0  bgame/bg_weapons.h (inlined)
static PlayerHeldWeapon *GetHeldWeapon(gclient_t *client, Weapon weapon)
{
	if (isWeaponNone(weapon))
		return nullptr;
	for (PlayerHeldWeapon &held : client->ps.heldWeapons)
	{
		if (held.weapon.weaponData == weapon.weaponData)
			return &held;
	}
	return nullptr;
}

// name made up: whether what players do in this game goes into its record
static bool IsMatchRecorded()
{
	return Com_SessionMode_IsMode(SESSIONMODE_ONLINE) && Dvar_GetBool(sv_running);
}

// 005C1A40 (14026C580)
void PlayerCmd_setBlockWeaponPickup(scr_entref_t entref)
{
	gclient_t *client = GetCommandPlayer(entref)->client;
	const char *name = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	Weapon weapon = G_GetWeaponForName(name);
	int block = Scr_GetInt(SCRIPTINSTANCE_SERVER, 1);
	if (PlayerHeldWeapon *held = GetHeldWeapon(client, weapon))
		held->blockWeaponPickup = block != 0;
	else
		SCR_ERROR(va("Cannot set blocked weapon pickup, player does not have %s", name));
}

// 005C44D0 (14026FBA0)
void PlayerCmd_setOffhandSecondaryClass(scr_entref_t entref)
{
	gentity_t *ent = GetCommandPlayer(entref);
	Weapon weapon = BG_FindWeaponForName(Scr_GetString(SCRIPTINSTANCE_SERVER, 0));
	const WeaponDef *weapDef = bg_weaponVariantDefs[weapon.weaponIdx]->weapDef;
	if (weapDef->offhandSlot != OFFHAND_SLOT_TACTICAL_GRENADE)
		return;
	if (weapDef->offhandClass == OFFHAND_CLASS_SMOKE_GRENADE)
		ent->client->ps.offhandSecondary = PLAYER_OFFHAND_SECONDARY_SMOKE;
	else if (weapDef->offhandClass == OFFHAND_CLASS_FLASH_GRENADE)
		ent->client->ps.offhandSecondary = PLAYER_OFFHAND_SECONDARY_FLASH;
	else
		SCR_ERROR("Invalid class to set Secondary offhand to.\n");
}

// 005C45C0 (14026FCD0)
void PlayerCmd_setOffhandPrimaryClass(scr_entref_t entref)
{
	gentity_t *ent = GetCommandPlayer(entref);
	Weapon weapon = BG_FindWeaponForName(Scr_GetString(SCRIPTINSTANCE_SERVER, 0));
	const WeaponDef *weapDef = bg_weaponVariantDefs[weapon.weaponIdx]->weapDef;
	if (weapDef->offhandSlot != OFFHAND_SLOT_LETHAL_GRENADE)
		return;
	if (weapDef->offhandClass == OFFHAND_CLASS_FRAG_GRENADE)
	{
		ent->client->ps.offhandPrimary = PLAYER_OFFHAND_PRIMARY_FRAG;
		Scr_AddString(SCRIPTINSTANCE_SERVER, "frag");
	}
	else if (weapDef->offhandClass == OFFHAND_CLASS_GEAR)
	{
		ent->client->ps.offhandPrimary = PLAYER_OFFHAND_PRIMARY_GEAR;
		Scr_AddString(SCRIPTINSTANCE_SERVER, "gear");
	}
	else
	{
		SCR_ERROR("Invalid class to set Primary offhand to.\n");
	}
}

// 005C5A60 (140271CC0): where the camera script is: a point, with angles if given, or an entity
void PlayerCmd_CameraSetPosition(scr_entref_t entref)
{
	enum { CAMERA_POSITION_POINT = 0x2, CAMERA_POSITION_ENTITY = 0x4 };  // descriptive
	gentity_t *ent = GetCommandPlayer(entref);
	const char *command;
	if (Scr_GetType(SCRIPTINSTANCE_SERVER, 0) == VAR_VECTOR)
	{
		vec3_t origin;
		vec3_t angles = {{0.0f, 0.0f, 0.0f}};
		Scr_GetVector(SCRIPTINSTANCE_SERVER, 0, origin);
		if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) > 1 && Scr_GetType(SCRIPTINSTANCE_SERVER, 1) == VAR_VECTOR)
			Scr_GetVector(SCRIPTINSTANCE_SERVER, 1, angles);
		command = va("%c %i %f %f %f %f %f %f", 'X', CAMERA_POSITION_POINT, origin.x, origin.y, origin.z, angles.x, angles.y,
		             angles.z);
	}
	else
	{
		command = va("%c %i %i", 'X', CAMERA_POSITION_ENTITY, Scr_GetEntity(0)->s.number);
	}
	SV_GameSendServerCommand(static_cast<ClientNum_t>(ent->s.clientNum), SV_CMD_RELIABLE, command);
}

// 005C5C60 (140271EF0): what the camera script follows: nothing, a point or an entity
void PlayerCmd_CameraSetLookAt(scr_entref_t entref)
{
	enum { CAMERA_LOOK_AT_POINT = 0x8, CAMERA_LOOK_AT_ENTITY = 0x10, CAMERA_LOOK_AT_NOTHING = 0x20 };  // descriptive
	gentity_t *ent = GetCommandPlayer(entref);
	const char *command;
	if (!Scr_GetNumParam(SCRIPTINSTANCE_SERVER))
	{
		command = va("%c %i", 'X', CAMERA_LOOK_AT_NOTHING);
	}
	else if (gScrVmPub[SCRIPTINSTANCE_SERVER].top->type == VAR_VECTOR)
	{
		vec3_t origin;
		Scr_GetVector(SCRIPTINSTANCE_SERVER, 0, origin);
		command = va("%c %i %f %f %f", 'X', CAMERA_LOOK_AT_POINT, origin.x, origin.y, origin.z);
	}
	else
	{
		command = va("%c %i %i", 'X', CAMERA_LOOK_AT_ENTITY, Scr_GetEntity(0)->s.number);
	}
	SV_GameSendServerCommand(static_cast<ClientNum_t>(ent->s.clientNum), SV_CMD_RELIABLE, command);
}

// 005C6200 (140273E30)
void PlayerCmd_SetViewmodel(scr_entref_t entref)
{
	gentity_t *ent = GetCommandPlayer(entref);
	const char *name = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	if (!name || !*name)
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, "usage: setviewmodel(<model name>)");
	ent->client->viewmodelIndex = G_ModelIndex(name);
}

// 005C6750 (1402744C0)
void PlayerCmd_dropItem(scr_entref_t entref)
{
	gentity_t *ent = GetCommandPlayer(entref);
	const char *name = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	Weapon weapon = G_GetWeaponForName(name);
	gentity_t *dropped = nullptr;
	if (isWeaponNone(weapon))
	{
		SCR_ERROR(va("Could not drop Item \"%s\" does not exist or has not been pre-cached.", name));
	}
	else
	{
		unsigned int tag = scr_const.tag_weapon_right;
		if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) > 1)
			tag = Scr_GetConstLowercaseString(SCRIPTINSTANCE_SERVER, 1);
		// the Store's Drop_Weapon looks the weapon's model up itself and never reads the one it is given
		dropped = Drop_Weapon(ent, weapon, 0, tag);
	}
	GScr_AddEntity(dropped);
}

// 005C63B0 (140273FE0)
void PlayerCmd_setSpawnWeapon(scr_entref_t entref)
{
	gentity_t *ent = GetCommandPlayer(entref);
	const char *name = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	const Weapon weapon = G_GetWeaponForName(name);
	if (weapon.weaponIdx >= bg_lastParsedWeaponIndex + 1 ||
	    !GetHeldWeapon(ent->client, weapon))  // BG_IsWeaponValid (inlined)
	{
		SCR_ERROR(va("Player does not have weapon %s", name));
		return;
	}
	const ClientNum_t clientNum = static_cast<ClientNum_t>(entref.entnum);
	ent->client->ps.weapon = weapon;
	ent->client->ps.weaponstate = 0;
	if (PlayerHeldWeapon *held = GetHeldWeapon(ent->client, weapon))
		held->heldBefore = true;
	if (BG_GetWeaponDef(weapon)->inventoryType == WEAPINVENTORY_ALTMODE)
	{
		const Weapon altWeapon = BG_GetAltWeapon(weapon);
		if (PlayerHeldWeapon *held = GetHeldWeapon(ent->client, altWeapon))
			held->heldBefore = true;
		ent->client->ps.lastWeaponAltModeSwitch = altWeapon;
	}
	G_SelectWeapon(clientNum, weapon);
	if (SV_IsTestClient(clientNum))
		level.bots[clientNum].weapon = weapon.weaponData;  // Bot_SwitchWeapon (inlined)
}

// 005C68C0 (140274620)
void PlayerCmd_dropScavengerItem(scr_entref_t entref)
{
	gentity_t *ent = GetCommandPlayer(entref);
	const char *name = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	Weapon weapon = G_GetWeaponForName(name);
	if (isWeaponNone(weapon))
		SCR_ERROR(va("Scavenger Item \"%s\" does not exist or has not been pre-cached.", name));
	gentity_t *dropped = Drop_Item(ent, weapon, 0.0f, 0);  // the Store compiled it for these two
	dropped->s.lerp.eFlags2 |= 0x800000;
	GScr_AddEntity(dropped);
}

// 005C6AA0 (1402748B0)
void PlayerCmd_BotAddGoal(scr_entref_t entref)
{
	client_t *cl = GetCommandBot(entref, BOT_ERROR("AddGoal"));
	if (!cl)
		return;
	vec3_t goal = {{0.0f, 0.0f, 0.0f}};
	pathnode_t *node = nullptr;
	if (Scr_GetType(SCRIPTINSTANCE_SERVER, 0) == VAR_VECTOR)
		Scr_GetVector(SCRIPTINSTANCE_SERVER, 0, goal);
	else
		node = Scr_GetPathnode(SCRIPTINSTANCE_SERVER, 0);
	const float radius = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 1);
	const int priority = Scr_GetInt(SCRIPTINSTANCE_SERVER, 2);
	const unsigned short notify = static_cast<unsigned short>(Scr_GetConstString(SCRIPTINSTANCE_SERVER, 3));
	Scr_AddBool(SCRIPTINSTANCE_SERVER, G_BotGoalAdd(cl, goal, node, radius, priority, notify));
}

// 005C6C20 (140274AB0, with G_BotGoalCancel inlined)
void PlayerCmd_BotCancelGoal(scr_entref_t entref)
{
	client_t *cl = GetCommandBot(entref, BOT_ERROR("CancelGoal"));
	if (!cl)
		return;
	unsigned short notify = Scr_GetConstString(SCRIPTINSTANCE_SERVER, 0);
	bot_t *bot = &level.bots[static_cast<int>(cl - svs.clients)];
	for (bot_goal_t &goal : bot->goals)
	{
		if (goal.notify == notify)
			Bot_GoalFailed(bot, &goal);
	}
}

// 005C6D00 (140274C20), G_BotAtGoal inlined: within the radius of the goal of that name, or of the current one
void PlayerCmd_BotAtGoal(scr_entref_t entref)
{
	client_t *cl = GetCommandBot(entref, BOT_ERROR("AtGoal"));
	if (!cl)
		return;
	unsigned short notify = 0;
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER))
		notify = static_cast<unsigned short>(Scr_GetConstString(SCRIPTINSTANCE_SERVER, 0));
	bot_t *bot = &level.bots[static_cast<int>(cl - svs.clients)];
	const bot_goal_t *goal = nullptr;
	if (notify)
	{
		for (int i = 0; i < 4 && !goal; ++i)
		{
			if (bot->goals[i].priority && bot->goals[i].notify == notify)
				goal = &bot->goals[i];
		}
	}
	else
		goal = Bot_GetCurrentGoal(bot);
	bool atGoal = false;
	if (goal)
	{
		const vec3_t &origin = bot->ent->currentOrigin;
		const float x = goal->position.x - origin.x;
		const float y = goal->position.y - origin.y;
		const float z = goal->position.z - origin.z;
		atGoal = y * y + x * x + z * z < goal->radius * goal->radius;
	}
	Scr_AddBool(SCRIPTINSTANCE_SERVER, atGoal);
}

// 005B1440  game_mp/bot.cpp's G_BotHasGoal and G_BotGetGoal (inlined): the goal in use with that name
static const bot_goal_t *G_BotFindGoal(const client_t *cl, unsigned short notify)
{
	for (const bot_goal_t &goal : level.bots[static_cast<int>(cl - svs.clients)].goals)
	{
		if (goal.priority && goal.notify == notify)
			return &goal;
	}
	return nullptr;
}

// 005C6E00 (140274E90)
void PlayerCmd_BotHasGoal(scr_entref_t entref)
{
	client_t *cl = GetCommandBot(entref, BOT_ERROR("HasGoal"));
	if (!cl)
		return;
	unsigned short notify = Scr_GetConstString(SCRIPTINSTANCE_SERVER, 0);
	Scr_AddBool(SCRIPTINSTANCE_SERVER, G_BotFindGoal(cl, notify) != nullptr);
}

// 005C6EF0 (140275040)
void PlayerCmd_BotGetGoal(scr_entref_t entref)
{
	client_t *cl = GetCommandBot(entref, BOT_ERROR("GetGoal"));
	if (!cl)
		return;
	unsigned short notify = Scr_GetConstString(SCRIPTINSTANCE_SERVER, 0);
	if (const bot_goal_t *goal = G_BotFindGoal(cl, notify))
	{
		vec3_t origin = goal->position;
		Scr_AddVector(SCRIPTINSTANCE_SERVER, origin);
	}
	else
	{
		Scr_AddUndefined(SCRIPTINSTANCE_SERVER);
	}
}

// 005C7030 (140275210)
void PlayerCmd_BotPressUseButton(scr_entref_t entref)
{
	client_t *cl = GetCommandBot(entref, BOT_ERROR("PressUseButton"));
	if (!cl)
		return;
	int duration = static_cast<int>(Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0) * 1000.0f);
	level.bots[cl->gentity->s.number].useButtonEndTime = level.time + duration;
}

// 005C7120 (140275350)
void PlayerCmd_BotGetLookaheadDist(scr_entref_t entref)
{
	client_t *cl = GetCommandBot(entref, BOT_ERROR("GetLookaheadDist"));
	if (!cl)
		return;
	const bot_t *bot = &level.bots[cl->gentity->s.number];
	Scr_AddFloat(SCRIPTINSTANCE_SERVER, bot->path.wPathLen > 0 ? bot->path.fLookaheadDist : 0.0f);
}

// 005C7250 (1402754C0)
void PlayerCmd_BotGetLookaheadDir(scr_entref_t entref)
{
	client_t *cl = GetCommandBot(entref, BOT_ERROR("GetLookaheadDir"));
	if (!cl)
		return;
	const bot_t *bot = &level.bots[cl->gentity->s.number];
	if (bot->path.wPathLen > 0)
	{
		vec3_t dir = bot->path.lookaheadDir;
		Scr_AddVector(SCRIPTINSTANCE_SERVER, dir);
	}
	else
	{
		Scr_AddUndefined(SCRIPTINSTANCE_SERVER);
	}
}

// 005C73F0 (140275640, with G_BotGetThreats inlined)
void PlayerCmd_BotFindThreats(scr_entref_t entref)
{
	client_t *cl = GetCommandBot(entref, BOT_ERROR("FindThreats"));
	if (!cl)
		return;
	float fov = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0);
	Scr_MakeArray(SCRIPTINSTANCE_SERVER);
	bot_threat_t threats[MAX_GENTITIES];
	int count = Bot_GetThreats(&level.bots[static_cast<int>(cl - svs.clients)], fov, threats, MAX_GENTITIES);
	for (int i = 0; i < count; ++i)
	{
		Scr_AddEntity(threats[i].ent);
		Scr_AddArray(SCRIPTINSTANCE_SERVER);
	}
}

// 005C7550 (140275800)
void PlayerCmd_BotSightTracePassed(scr_entref_t entref)
{
	client_t *cl = GetCommandBot(entref, BOT_ERROR("BotSightTracePassed"));
	if (!cl)
		return;
	gentity_t *ent = Scr_GetEntity(0);
	vec3_t point;
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) > 1)
		Scr_GetVector(SCRIPTINSTANCE_SERVER, 1, point);
	else if (ent->client)
		G_GetPlayerBodyViewOrigin(&ent->client->ps, point, 1);
	else
		G_EntityCentroid(ent, point);
	Scr_AddBool(SCRIPTINSTANCE_SERVER, G_BotSightTrace(cl, ent, point));
}

// 005C76B0 (1402759E0, with Bot_SetFailsafeNode and Bot_PathClear inlined)
void PlayerCmd_BotSetFailsafeNode(scr_entref_t entref)
{
	client_t *cl = GetCommandBot(entref, BOT_ERROR("BotSetFailsafeNode"));
	if (!cl)
		return;
	pathnode_t *node = nullptr;
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER))
		node = Scr_GetPathnode(SCRIPTINSTANCE_SERVER, 0);
	bot_t *bot = &level.bots[cl->gentity->s.number];
	bot->failsafe = node;
	if (bot->path.wPathLen > 0)
	{
		Bot_FreePath(bot);
		Path_Clear(&bot->path);
		bot->path.iPathClearedTime = level.time;
	}
}

// 005C77A0 (140275B40), Bot_PredictPosition inlined: where the entity will be in so many of the server's 50 ms frames, if
// it is a player that keeps his velocity
void PlayerCmd_BotPredictPosition(scr_entref_t entref)
{
	gentity_t *bot = GetCommandPlayer(entref);
	if (!svs.clients[bot->s.number].bIsTestClient)
	{
		SCR_ERROR(va(BOT_ERROR("PredictPosition"), bot->client->name));
		return;
	}
	const gentity_t *ent = Scr_GetEntity(0);
	const int numFrames = Scr_GetInt(SCRIPTINSTANCE_SERVER, 1);
	vec3_t position;
	if (ent->client)
	{
		enum { TR_LINEAR = 3, FRAME_MSEC = 50 };
		trajectory_t tr;  // its duration isn't set, nor read for this type
		tr.trType = TR_LINEAR;
		tr.trTime = level.time;
		tr.trBase = ent->currentOrigin;
		tr.trDelta = level.clients[ent->s.number].ps.velocity;
		BG_EvaluateTrajectory(&tr, level.time + numFrames * FRAME_MSEC, position);
	}
	else
		position = ent->currentOrigin;
	Scr_AddVector(SCRIPTINSTANCE_SERVER, position);
}

// 005C78C0 (140275D50): both guns, or with an argument the right (1) or the left one (2)
void PlayerCmd_BotPressAttackButton(scr_entref_t entref)
{
	client_t *cl = GetCommandBot(entref, BOT_ERROR("PressAttackButton"));
	if (!cl)
		return;
	int button = BOT_ATTACK;
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) == 1)
	{
		int gun = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
		if (gun == 1)
			button = BOT_ATTACK_RIGHT;
		else if (gun == 2)
			button = BOT_ATTACK_LEFT;
		else
			return;
	}
	level.bots[cl->gentity->s.number].flags |= button;
}

// 005C79D0 (140275EC0)
void PlayerCmd_BotPressDTPButton(scr_entref_t entref)
{
	if (client_t *cl = GetCommandBot(entref, BOT_ERROR("PressDTPButton")))
		level.bots[cl->gentity->s.number].flags |= BOT_DTP;
}

// 005C7AA0 (140275FD0)
void PlayerCmd_BotAllowAttack(scr_entref_t entref)
{
	client_t *cl = GetCommandBot(entref, BOT_ERROR("AllowAttack"));
	if (!cl)
		return;
	if (Scr_GetInt(SCRIPTINSTANCE_SERVER, 0))
		level.bots[cl->gentity->s.number].flags |= BOT_ALLOW_ATTACK;
	else
		level.bots[cl->gentity->s.number].flags &= ~BOT_ALLOW_ATTACK;
}

// 005C7B80 (140276110)
void PlayerCmd_BotPressMelee(scr_entref_t entref)
{
	if (client_t *cl = GetCommandBot(entref, BOT_ERROR("Melee")))
		level.bots[cl->gentity->s.number].flags |= BOT_MELEE;
}

// 005C7C50 (140276220)
void PlayerCmd_BotAllowAds(scr_entref_t entref)
{
	client_t *cl = GetCommandBot(entref, BOT_ERROR("AllowAds"));
	if (!cl)
		return;
	if (Scr_GetInt(SCRIPTINSTANCE_SERVER, 0))
		level.bots[cl->gentity->s.number].flags |= BOT_ALLOW_ADS;
	else
		level.bots[cl->gentity->s.number].flags &= ~BOT_ALLOW_ADS;
}

// 005C7D30 (140276360), Bot_TryThrowGrenade (005B5550) inlined
void PlayerCmd_BotThrowGrenade(scr_entref_t entref)
{
	client_t *cl = GetCommandBot(entref, BOT_ERROR("ThrowGrenade"));
	if (!cl)
		return;
	const Weapon weapon = G_GetWeaponForName(Scr_GetString(SCRIPTINSTANCE_SERVER, 0));
	vec3_t target;
	Scr_GetVector(SCRIPTINSTANCE_SERVER, 1, target);
	bot_t *bot = &level.bots[cl - svs.clients];
	const playerState_s *ps = &level.clients[bot->ent->s.number].ps;
	bool thrown = false;
	if (Dvar_GetBool(bot_AllowGrenades) && !isWeaponNone(weapon) && BG_WeaponAmmo(ps, weapon) > 0 &&
	    isWeaponNone(bot->aim.grenadeWeapon) && bot->aim.grenadeTime <= level.time)
	{
		target.z -= ps->viewHeightCurrent;
		vec3_t dir;
		Bot_ProjectileTry(bot, target, weapon, dir);
		bot->aim.grenadeTime = level.time + 1000;
		thrown = !isWeaponNone(bot->aim.grenadeWeapon);
	}
	Scr_AddBool(SCRIPTINSTANCE_SERVER, thrown);
}

// 005C7E60 (140276600)
void PlayerCmd_BotLookAt(scr_entref_t entref)
{
	client_t *cl = GetCommandBot(entref, BOT_ERROR("LookAt"));
	if (!cl)
		return;
	vec3_t lookAt;
	Scr_GetVector(SCRIPTINSTANCE_SERVER, 0, lookAt);
	bot_t *bot = &level.bots[cl->gentity->s.number];
	bot->vLookAt = lookAt;
	bot->flags |= BOT_LOOK_AT;
}

// 005C7F70 (140276750)
void PlayerCmd_BotClearLookAt(scr_entref_t entref)
{
	if (client_t *cl = GetCommandBot(entref, BOT_ERROR("ClearLookAt")))
		level.bots[cl->gentity->s.number].flags &= ~BOT_LOOK_AT;
}

// 00957320  bgame/bg_unlockable_items_mp.cpp:4466 (inlined with resetKillstreaks set): the class's own item in each slot,
// or the slot's default
static void BG_UnlockablesEquipDefaultClass(const CACRoot &cacRoot, int customClass, int defaultClass)
{
	for (int slot = 0; slot < LOADOUTSLOT_COUNT; ++slot)
	{
		int itemIndex = s_unlockableItems.defaultClassLoadouts[defaultClass][slot];
		if (itemIndex == -1)
			itemIndex = s_unlockableItems.defaultItems[slot];
		if (s_loadoutNames[slot])
			BG_UnlockablesSetLoadoutItem(cacRoot, customClass, slot, itemIndex);
	}
}

// 005C8040 (140276860)
void PlayerCmd_BotSetDefaultClass(scr_entref_t entref)
{
	gentity_t *ent = GetCommandPlayer(entref);
	if (!svs.clients[ent->s.number].bIsTestClient)
	{
		SCR_ERROR(va(BOT_ERROR("BotSetDefaultClass"), ent->client->name));
		return;
	}
	int customClass = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	const char *name = Scr_GetString(SCRIPTINSTANCE_SERVER, 1);
	int defaultClass = BG_UnlockablesGetClassIndexFromName(name);
	if (defaultClass == -1)
		SCR_ERROR(va("BotSetDefaultClass(): unknown class name %s", name));
	const CACRoot cacRoot = Scr_GetCACRoot(ent, static_cast<loadoutClass_t>(customClass));
	BG_UnlockablesEquipDefaultClass(cacRoot, customClass, defaultClass);
}

// 005C86F0 (140277480)
void PlayerCmd_BotLeaveGame(scr_entref_t entref)
{
	if (client_t *cl = GetCommandBot(entref, BOT_ERROR("BotLeaveGame")))
		SV_DropClient(cl, "EXE_DISCONNECTED", true);
}

// 005C87D0 (140277580, with PM_StartWeaponAnim inlined)
void ForceGrenadeThrow(playerState_s *ps)
{
	const WeaponDef *weapDef = bg_weaponVariantDefs[ps->offHandWeapon.weaponIdx]->weapDef;
	if (ps->weaponstate != WEAPON_OFFHAND_PREPARE && ps->weaponstate != WEAPON_OFFHAND_HOLD &&
	    ps->weaponstate != WEAPON_OFFHAND)
		return;
	ps->weaponstate = WEAPON_OFFHAND_DETONATE;
	ps->weaponTime = BG_GetFireTime(ps->offHandWeapon);
	ps->weaponDelay = weapDef->iFireDelay;
	ps->weapFlags |= 2;
	if (ps->pm_type < 10)
		ps->weapAnim = (~ps->weapAnim & WEAPANIM_TOGGLE) | WEAP_ATTACK;
}

// 005C89C0 (1402777A0)
void PlayerCmd_ForceGrenadeThrow(scr_entref_t entref)
{
	ForceGrenadeThrow(&GetCommandPlayer(entref)->client->ps);
}

// 005C9D90 (14027A560)
void PlayerCmd_GetVehicleOccupied(scr_entref_t entref)
{
	gentity_t *ent = GetCommandPlayer(entref);
	if (!(ent->client->ps.eFlags & EF_VEHICLE_DRIVER))
		return;
	if (ent->ownerNum.number)
		Scr_AddEntity(&g_entities[ent->ownerNum.number - 1]);
	else
		SCR_ERROR(va("Player %s is attached to a vehicle but has no owner", ent->client->name));
}

// 005CA300 (14027ACC0)
void PlayerCmd_OpenMenuNoMouse(scr_entref_t entref)
{
	gentity_t *ent = GetCommandPlayer(entref);
	if (ent->client->connected != CON_CONNECTED)
	{
		Scr_AddInt(SCRIPTINSTANCE_SERVER, 0);
		return;
	}
	const int menu = GScr_GetScriptMenuIndex(Scr_GetString(SCRIPTINSTANCE_SERVER, 0));
	char command[64];
	_snprintf_legacy(command, sizeof(command), "%c %i 1", 'N', menu);
	command[sizeof(command) - 1] = '\0';
	if (entref.entnum < Dvar_GetInt(com_maxclients))
		SV_SendServerCommand(&svs.clients[entref.entnum], SV_CMD_RELIABLE, "%s", command);
	Scr_AddInt(SCRIPTINSTANCE_SERVER, 1);
}

// 005CAE30 (14027C160)
void PlayerCmd_spawn(scr_entref_t entref)
{
	gentity_t *ent = GetCommandPlayer(entref);
	vec3_t origin;
	vec3_t angles;
	Scr_GetVector(SCRIPTINSTANCE_SERVER, 0, origin);
	Scr_GetVector(SCRIPTINSTANCE_SERVER, 1, angles);
	ClientSpawn(ent, origin, angles);
	if (IsMatchRecorded() && ent->client->sessionState == SESS_STATE_PLAYING)
		MatchRecordSpawn(ent->client);
}

// 005CB140 (14027C5B0)
void PlayerCmd_RecordKillstreak(scr_entref_t entref)
{
	gentity_t *ent = GetCommandPlayer(entref);
	if (IsMatchRecorded())
		MatchRecorder_RecordKillstreakEvent(ent->client, Scr_GetInt(SCRIPTINSTANCE_SERVER, 0));
}

// 005CB200 (14027C6A0)
void PlayerCmd_RecordKillstreakEnd(scr_entref_t entref)
{
	gentity_t *ent = GetCommandPlayer(entref);
	if (IsMatchRecorded())
		MatchRecorder_RecordKillstreakEndEvent(ent->client, Scr_GetInt(SCRIPTINSTANCE_SERVER, 0));
}

// 005CB2C0 (14027C790)
void PlayerCmd_RecordGameEvent(scr_entref_t entref)
{
	gentity_t *ent = GetCommandPlayer(entref);
	if (IsMatchRecorded())
		MatchRecorder_RecordGameEvent(ent->client, Scr_GetString(SCRIPTINSTANCE_SERVER, 0));
}

// 005CB440 (14027CAA0)
void PlayerCmd_RecordMedal(scr_entref_t entref)
{
	gentity_t *ent = GetCommandPlayer(entref);
	if (IsMatchRecorded())
		MatchRecorder_RecordScoreEvent(ent->client, Scr_GetString(SCRIPTINSTANCE_SERVER, 0));
}

// 005CC1E0  (inlined): what a server command can't carry in quotes, and the apostrophe of Windows' own character set,
// become plain apostrophes
static void CleanStringForNetwork(const char *inString, char *const outString, int outStringSize)
{
	memset(outString, 0, outStringSize);
	for (int i = 0; i < outStringSize - 1 && inString[i]; ++i)
		outString[i] = inString[i] == '\x92' || inString[i] == '"' ? '\'' : inString[i];
}
T6_STATIC char clientDvarValue[1024] T6_AT("", "store_clientDvarValue");  // name made up

// 005CC240 (14027DD90): a localized string is put together from all the arguments, anything else is the first one
void SetClientDvar(scr_entref_t entref, dvar_cmd_t dvar)
{
	GetCommandPlayer(entref);
	char message[1024];
	const char *value;
	if (Scr_GetType(SCRIPTINSTANCE_SERVER, 0) == VAR_ISTRING)
	{
		Scr_ConstructMessageString(0, Scr_GetNumParam(SCRIPTINSTANCE_SERVER) - 1, "Client Dvar Value", message,
		                           sizeof(message));
		value = message;
	}
	else
	{
		value = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	}
	CleanStringForNetwork(value, clientDvarValue, sizeof(clientDvarValue));
	SV_GameSendServerCommand(static_cast<ClientNum_t>(entref.entnum), SV_CMD_RELIABLE,
	                         va("%c %d \"%s\"", '^', dvar, clientDvarValue));
}

// 005CC5A0 (14027E0B0): a localized string is put together from the arguments after the first
void PlayerCmd_SetClientProfileVar(scr_entref_t entref)
{
	GetCommandPlayer(entref);
	const char *name = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	char message[1024];
	const char *value;
	if (Scr_GetType(SCRIPTINSTANCE_SERVER, 1) == VAR_ISTRING)
	{
		Scr_ConstructMessageString(1, Scr_GetNumParam(SCRIPTINSTANCE_SERVER) - 1, "Client Profile Value", message,
		                           sizeof(message));
		value = message;
	}
	else
		value = Scr_GetString(SCRIPTINSTANCE_SERVER, 1);
	if (!GamerProfile_IsValidProfileVariable(name))
	{
		SCR_ERROR(va("Profile Variable %s has an invalid name", name));
		return;
	}
	char clean[1024];
	CleanStringForNetwork(value, clean, sizeof(clean));
	SV_GameSendServerCommand(static_cast<ClientNum_t>(entref.entnum), SV_CMD_RELIABLE,
	                         va("%c %s \"%s\"", '`', name, clean));
}

// 005CC760 (14027E2B0)
void PlayerCmd_SetClientUIVisibilityFlag(scr_entref_t entref)
{
	gentity_t *ent = GetCommandPlayer(entref);
	const char *name = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	const int value = Scr_GetInt(SCRIPTINSTANCE_SERVER, 1);
	int bit;
	if (!I_stricmp("hud_visible", name))
		bit = 0;
	else if (!I_stricmp("g_compassShowEnemies", name))
		bit = 1;
	else if (!I_stricmp("radar_client", name))
		bit = 2;
	else if (!I_stricmp("killcam_nemesis", name))
		bit = 3;
	else
	{
		SCR_ERROR(va("PlayerCmd_SetClientFlag: Couldn't find a matching bit for flag name : %s ", name));
		return;
	}
	gclient_t *client = &level.clients[ent->s.number];
	if (value)
		client->clientUIVisibilityFlags |= 1 << bit;
	else
		client->clientUIVisibilityFlags &= ~(1 << bit);
}

// 005CDEB0 (1402800D0): in seconds
void PlayerCmd_SetSprintDuration(scr_entref_t entref)
{
	gentity_t *ent = GetCommandPlayer(entref);
	float duration = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0);
	if (!(duration >= 0.0f))
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, "setsprintduration: duration must be >= 0");
	else if (!(duration < MAX_SPRINT_SECONDS))
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, va("setsprintduration: duration must be < %d", MAX_SPRINT_SECONDS));
	else
		ent->client->ps.sprintDuration = static_cast<int>(duration * 1000.0f);
}

// 005CDFB0 (1402801E0): in seconds
void PlayerCmd_SetSprintCooldown(scr_entref_t entref)
{
	gentity_t *ent = GetCommandPlayer(entref);
	float duration = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0);
	if (!(duration >= 0.0f))
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, "setsprintcooldown: duration must be >= 0");
	else if (!(duration < MAX_SPRINT_SECONDS))
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, va("setsprintcooldown: duration must be < %d", MAX_SPRINT_SECONDS));
	else
		ent->client->ps.sprintCooldown = static_cast<int>(duration * 1000.0f);
}

// 005CE0B0 (1402802F0)
void PlayerCmd_SetSpreadOverride(scr_entref_t entref)
{
	gentity_t *ent = GetCommandPlayer(entref);
	int spread = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	if (spread < 1)
	{
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, "setspreadoverride: spread must be > 0");
	}
	else if (spread >= MAX_SPREAD_OVERRIDE)
	{
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, va("setspreadoverride: spread must be < %d", MAX_SPREAD_OVERRIDE));
	}
	else
	{
		ent->client->ps.spreadOverride = spread;
		ent->client->ps.spreadOverrideState = 2;
	}
}

// 005CE360 (1402805F0)
void PlayerCmd_GetGuid(scr_entref_t entref)
{
	GetCommandPlayer(entref);
	Scr_AddInt(SCRIPTINSTANCE_SERVER, SV_GetGuid(static_cast<ClientNum_t>(entref.entnum)));
}

// name made up: the players' xuids by client number, as PlayerCmd_GetXuid reads them
extern unsigned __int64 store_playerXuids[];

// 005CE3F0 (1402806B0)
void PlayerCmd_GetXuid(scr_entref_t entref)
{
	gentity_t *ent = GetCommandPlayer(entref);
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) > 1)
		SCR_ERROR("USAGE: self getXuid()\n");
	if (!ent->client)
	{
		Scr_AddString(SCRIPTINSTANCE_SERVER, "0");
		return;
	}
	char xuid[128];
	_snprintf_legacy(xuid, sizeof(xuid), "%llx", store_playerXuids[ent->client->clientIndex]);
	xuid[sizeof(xuid) - 1] = '\0';
	Scr_AddString(SCRIPTINSTANCE_SERVER, xuid);
}

// 005CFEA0 (140282850)
void PlayerCmd_SetRank(scr_entref_t entref)
{
	gentity_t *ent = GetCommandPlayer(entref);
	unsigned int rank = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	if (rank >= MAX_RANK)
	{
		SCR_ERROR(va("'%i' is an illegal rank value.  Must be less than %i.\n", rank, MAX_RANK));
		return;
	}
	ent->client->rank = rank;
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) < 2)
		return;
	unsigned int prestige = Scr_GetInt(SCRIPTINSTANCE_SERVER, 1);
	if (prestige >= MAX_RANK)
		SCR_ERROR(va("'%i' is an illegal prestige value.  Must be less than %i.\n", prestige, MAX_RANK));
	else
		ent->client->prestige = prestige;
}

// 005D10A0 (140283F70)
void PlayerCmd_UnlinkFromMissile(scr_entref_t entref)
{
	gentity_t *ent = GetCommandPlayer(entref);
	if (ent->client->ps.viewlocked_entNum == MAX_GENTITIES - 1)
		SCR_ERROR("UnlinkFromMissile(): player is not linked to a missile");
	ent->client->ps.eFlags2 &= ~EF2_LINKED_TO_MISSILE;
	ent->client->ps.viewlocked_entNum = MAX_GENTITIES - 1;
}

// 005D1580 (140284640): without a weapon that the player holds it writes through null
void PlayerCmd_SetHeldWeaponModel(scr_entref_t entref)
{
	gclient_t *client = GetCommandPlayer(entref)->client;
	Weapon weapon = client->ps.weapon;
	PlayerHeldWeapon *held = GetHeldWeapon(client, weapon);
	const WeaponDef *weapDef = bg_weaponVariantDefs[weapon.weaponIdx]->weapDef;
	int model = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	if (model < 0 || model >= MAX_HELD_WEAPON_MODELS)
	{
		SCR_ERROR(va("SetHeldWeaponModel called with an invalid model variant: %i, valid is 0-15", model));
	}
	if (!weapDef->gunXModel[model])
		model = 0;
	held->model = static_cast<unsigned char>(model);
}
#endif
