// game_mp/g_client_script_cmd_mp.cpp: session details, chat, movement and death.
#ifdef T6_STORE
#include "game_mp/g_client_script_cmd_mp_store.h"
#include "game/g_script_args_store.h"
#include "bgame/bg_unlockables_store.h"
#include "live/live_sessions.h"

enum hitLocation_t : int;
void player_die(gentity_t *self, gentity_t *inflictor, gentity_t *attacker, int damage, int meansOfDeath, Weapon weapon,
                const vec3_t *direction, hitLocation_t hitLoc, int timeOffset);
void G_Say(gentity_t *entity, gentity_t *target, int mode, const char *text);
bool Session_IsHost(SessionData *session, ClientNum_t client);
CACRoot Scr_GetCACRoot(gentity_t *entity, loadoutClass_t customClass);

static void PlayerSay(scr_entref_t entref, int mode)
{
	gentity_t *entity = GetCommandPlayer(entref);
	char message[1024];
	Scr_ConstructMessageString(0, Scr_GetNumParam(SCRIPTINSTANCE_SERVER) - 1, "Client Chat Message",
	                           message + 1, sizeof(message) - 1);
	message[0] = 0x14;
	G_Say(entity, nullptr, mode, message);
}

// 005C2480  g_client_script_cmd_mp.cpp:571 (14026CF40)
void PlayerCmd_calcPlayerOptions(scr_entref_t entref)
{
	gentity_t *entity = GetCommandPlayer(entref);
	// B1015: the class lookup result is discarded. The command always pushes zero.
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) == 1)
		Scr_GetCACRoot(entity, static_cast<loadoutClass_t>(Scr_GetInt(SCRIPTINSTANCE_SERVER, 0)));
	Scr_AddInt(SCRIPTINSTANCE_SERVER, 0);
}

// 005C8FE0  g_client_script_cmd_mp.cpp:4302 (140279350)
void PlayerCmd_Suicide(scr_entref_t entref)
{
	gentity_t *entity = GetCommandPlayer(entref);
	entity->health = 0;
	playerState_s &ps = entity->client->ps;
	ps.stats[0] = 0;
	ps.eFlags2 &= ~0x10000000;
	ps.linkFlags &= ~4;
	player_die(entity, entity, entity, 100000, 13, Weapon{}, nullptr, static_cast<hitLocation_t>(0), 0);  // MOD_SUICIDE
}

// 005CCB70  g_client_script_cmd_mp.cpp:5906 (14027E9C0)
void PlayerCmd_IsTalking(scr_entref_t entref)
{
	gclient_t *client = GetCommandPlayer(entref)->client;
	unsigned elapsed = static_cast<unsigned>(level.time) - static_cast<unsigned>(client->lastVoiceTime);
	Scr_AddBool(SCRIPTINSTANCE_SERVER, elapsed < 500);
}

// 005CD840  g_client_script_cmd_mp.cpp:6179 (14027F800)
void PlayerCmd_SayAll(scr_entref_t entref)
{
	PlayerSay(entref, 0);
}

// 005CD930  g_client_script_cmd_mp.cpp:6204 (14027F8D0)
void PlayerCmd_SayTeam(scr_entref_t entref)
{
	PlayerSay(entref, 1);
}

// 005CDDD0  g_client_script_cmd_mp.cpp:6350 (14027FF80)
void PlayerCmd_ForceSlick(scr_entref_t entref)
{
	gentity_t *entity = GetCommandPlayer(entref);
	bool wasSlick = (entity->client->ps.pm_flags & 0x40000000) != 0;
	if (Scr_GetInt(SCRIPTINSTANCE_SERVER, 0))
		entity->client->ps.pm_flags |= 0x40000000;
	else
		entity->client->ps.pm_flags &= ~0x40000000;
	Scr_AddBool(SCRIPTINSTANCE_SERVER, wasSlick);
}

// 005CE530  g_client_script_cmd_mp.cpp:6544 (140280870)
void PlayerCmd_IsHost(scr_entref_t entref)
{
	int index = GetCommandPlayer(entref)->client->clientIndex;
	Scr_AddBool(SCRIPTINSTANCE_SERVER, Session_IsHost(&g_serverSession, static_cast<ClientNum_t>(index)));
}

// 005CE5F0  g_client_script_cmd_mp.cpp:6580 (1402809B0)
void PlayerCmd_IsHostForBots(scr_entref_t entref)
{
	GetCommandPlayer(entref);
	PlayerCmd_IsHost(entref);
}

// 005D1A90  g_client_script_cmd_mp.cpp:8086 (140284AF0)
void PlayerCmd_GetSnapshotAckIndex(scr_entref_t entref)
{
	gentity_t *entity = GetCommandPlayer(entref);
	Scr_AddInt(SCRIPTINSTANCE_SERVER, svs.clients[entity->s.number].messageAcknowledge);
}
#endif
