// server/sv_game.cpp, server_mp/sv_net_chan_mp.cpp and sv_ccmds_mp.cpp (CoDMPServer_PC: sv_game.obj, sv_net_chan_mp.obj,
// sv_ccmds_mp.obj), the Store build's functions.
#ifdef T6_STORE
#define T6_SOURCE "server/sv_game.cpp"

#include <string.h>

#include "game/g_script.h"
#include "qcommon/qcommon.h"
#include "server/server.h"
#include "t6_static.h"
#include "universal/dvar.h"

extern const dvar_t *com_maxclients;
extern CmdArgs sv_cmd_args;
extern bool store_svMigrating;  // name made up: SV_IsMigrating's
void SV_SendServerCommand(client_t *cl, svscmd_type type, const char *fmt, ...);
bool Netchan_TransmitNextFragment(netchan_t *chan);
bool IsServerRunning();
void SV_MatchEnd();
void SV_MigrationStart(const char *reason);

// 006EB790  server/sv_game.cpp:151 (1403D0C50): to one client, or to all (-1)
void SV_GameSendServerCommand(ClientNum_t clientNum, svscmd_type type, const char *text)
{
	if (clientNum == INVALID_CLIENT_INDEX)
	{
		SV_SendServerCommand(nullptr, type, "%s", text);
		return;
	}
	const int maxClients = Dvar_GetInt(com_maxclients);
	if (clientNum >= 0 && clientNum < maxClients)
		SV_SendServerCommand(&svs.clients[clientNum], type, "%s", text);
}

// 006EC3A0  server/sv_game.cpp:966 (1403D19C0)
int SV_GetGuid(ClientNum_t clientNum)
{
	if (clientNum >= 0 && clientNum < Dvar_GetInt(com_maxclients))
		return svs.clients[clientNum].guid;
	return 0;
}

// 006ED530  server_mp/sv_init_mp.cpp:385 (1403D26C0)
void SV_GetUserinfo(int index, char *buffer, int bufferSize)
{
	if (index < 0 || index >= Dvar_GetInt(com_maxclients))
		Com_Error(ERR_DROP, "\x15" "SV_GetUserinfo: bad index %i\n", index);
	I_strncpyz(buffer, svs.clients[index].userinfo, bufferSize);
}

// 006F6290  server_mp/sv_net_chan_mp.cpp:107 (1403DB360): with the last fragment gone, the snapshot of the next message
// starts empty
bool SV_Netchan_TransmitNextFragment(client_t *client, netchan_t *chan)
{
	const bool result = Netchan_TransmitNextFragment(chan);
	if (!chan->unsentFragments)
	{
		clientSnapshot_t &frame = client->frames[chan->outgoingSequence & svs.packetBackupMask];
		memset(&frame, 0, sizeof(frame));
		frame.matchStateIndex = svs.nextSnapshotMatchStates;
		frame.firstEntityIndex = svs.nextSnapshotEntities;
		frame.firstClientIndex = svs.nextSnapshotClients;
	}
	return result;
}

// 006E4770  server_mp/sv_ccmds_mp.cpp:1720 (1403C8620): the host leaves; a private match just ends
void SV_HostMigrationStart_f()
{
	if (!Com_SessionMode_IsMode(SESSIONMODE_ONLINE) || Com_SessionMode_IsMode(SESSIONMODE_PRIVATE))
	{
		SV_MatchEnd();
		return;
	}
	if (!IsServerRunning() || store_svMigrating)
		return;
	// SV_Cmd_Argc and SV_Cmd_Argv, inlined
	SV_MigrationStart(sv_cmd_args.argc[sv_cmd_args.nesting] == 2 ? sv_cmd_args.argv[sv_cmd_args.nesting][1] : nullptr);
}
#endif
