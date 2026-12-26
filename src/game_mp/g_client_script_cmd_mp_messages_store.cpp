// game_mp/g_client_script_cmd_mp.cpp: menu, sound, camera and strike commands sent by players.
#ifdef T6_STORE
#include "game_mp/g_client_script_cmd_mp_store.h"
#include "game_mp/g_event_store.h"
#include "server/server.h"
#include "universal/dvar.h"
#include <stddef.h>

extern const dvar_t *com_maxclients;
extern const dvar_t *g_broadcastLocalSound;
extern "C" int _snprintf_legacy(char *buffer, size_t count, const char *format, ...);
unsigned SND_FindAliasId(const char *name);
static_assert(__builtin_offsetof(gclient_t, spectatorClient) == 0x5680, "gclient_t.spectatorClient");
static_assert(__builtin_offsetof(level_locals_t, maxclients) == 0x80, "level_locals_t.maxclients");

// name made up: the formatted local sound command and spectator fanout common to play and stop.
static void SendLocalSound(unsigned number, int command)
{
	unsigned alias = SND_FindAliasId(Scr_GetString(SCRIPTINSTANCE_SERVER, 0));
	char svcmd[64];
	_snprintf_legacy(svcmd, sizeof(svcmd), "%c %i", command, static_cast<int>(alias));
	svcmd[sizeof(svcmd) - 1] = 0;
	if (static_cast<int>(number) < Dvar_GetInt(com_maxclients))
		SV_SendServerCommand(&svs.clients[number], SV_CMD_CAN_IGNORE, "%s", svcmd);
	if (Dvar_GetBool(g_broadcastLocalSound))
	{
		// 005D6510  G_SpectatorsSendServerCommand (inlined)
		for (int i = 0; i < level.maxclients; ++i)
		{
			const gclient_t &client = level.clients[i];
			if (client.spectatorClient == static_cast<int>(number) && client.team == 9)  // TEAM_SPECTATOR
				SV_GameSendServerCommand(static_cast<ClientNum_t>(i), SV_CMD_CAN_IGNORE, svcmd);
		}
	}
}

// name made up: the two strike commands differ only in the letter after the position and heading.
static void SendClientStrike(int kind)
{
	vec3_t position;
	Scr_GetVector(SCRIPTINSTANCE_SERVER, 0, position);
	int heading = Scr_GetInt(SCRIPTINSTANCE_SERVER, 1);
	const char *first = Scr_GetString(SCRIPTINSTANCE_SERVER, 2);
	const char *second = Scr_GetString(SCRIPTINSTANCE_SERVER, 3);
	int owner = Scr_GetInt(SCRIPTINSTANCE_SERVER, 4);
	const char *exitType = Scr_GetString(SCRIPTINSTANCE_SERVER, 5);
	int last = Scr_GetInt(SCRIPTINSTANCE_SERVER, 6);
	// B1024: parameter 3 contributes its second byte, even for an empty string.
	SV_SendServerCommand(nullptr, SV_CMD_RELIABLE, "%s",
	                     va("%c %f %f %f %i %c %c %c %i %c %i %i", 'V', position.x, position.y, position.z,
	                        heading, kind, first[0], second[1], owner, exitType[0], level.time, last));
}

// 005C59A0  g_client_script_cmd_mp.cpp:1835 (140271BE0)
void PlayerCmd_CameraActivate(scr_entref_t entref)
{
	gentity_t *entity = GetCommandPlayer(entref);
	bool active = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0) != 0;
	SV_GameSendServerCommand(static_cast<ClientNum_t>(entity->s.clientNum), SV_CMD_RELIABLE, va("%c %i", 'X', active));
}

// 005CA440  g_client_script_cmd_mp.cpp:4968 (14027AED0)
void PlayerCmd_CloseMenu(scr_entref_t entref)
{
	GetCommandPlayer(entref);
	char svcmd[64];
	_snprintf_legacy(svcmd, sizeof(svcmd), "%c", 'M');
	svcmd[sizeof(svcmd) - 1] = 0;
	if (entref.entnum < Dvar_GetInt(com_maxclients))
		SV_SendServerCommand(&svs.clients[entref.entnum], SV_CMD_RELIABLE, "%s", svcmd);
}

// 005CA510  g_client_script_cmd_mp.cpp:4991 (14027AFD0)
void PlayerCmd_CloseInGameMenu(scr_entref_t entref)
{
	GetCommandPlayer(entref);
	char svcmd[32];
	_snprintf_legacy(svcmd, sizeof(svcmd), "%c", '@');
	svcmd[sizeof(svcmd) - 1] = 0;
	if (entref.entnum < Dvar_GetInt(com_maxclients))
		SV_SendServerCommand(&svs.clients[entref.entnum], SV_CMD_RELIABLE, "%s", svcmd);
}

// 005CC8B0  g_client_script_cmd_mp.cpp:5840 (14027E600)
void PlayerCmd_PlayClientAirstrike(scr_entref_t entref)
{
	GetCommandPlayer(entref);
	SendClientStrike('a');
}

// 005CCA10  g_client_script_cmd_mp.cpp:5874 (14027E7E0)
void PlayerCmd_PlayClientNapalm(scr_entref_t entref)
{
	GetCommandPlayer(entref);
	SendClientStrike('n');
}

// 005CD650  g_client_script_cmd_mp.cpp:6120 (14027F480)
void ScrCmd_PlayLocalSound(scr_entref_t entref)
{
	GetCommandPlayer(entref);
	Scr_GetString(SCRIPTINSTANCE_SERVER, 0);  // Read twice in both builds and server 005CD6DE/005CD6E7.
	SendLocalSound(entref.entnum, 'B');
}

// 005CD750  g_client_script_cmd_mp.cpp:6142 (14027F640)
void ScrCmd_StopLocalSound(scr_entref_t entref)
{
	GetCommandPlayer(entref);
	SendLocalSound(entref.entnum, 'C');
}

// 005D18B0  g_client_script_cmd_mp.cpp:8051 (140284900)
void PlayerCmd_SetRiotshieldFailHint(scr_entref_t entref)
{
	gentity_t *entity = GetCommandPlayer(entref);
	G_AddEvent(entity, 0xD5, 0);  // EV_CANNOTPLANT
}
#endif
