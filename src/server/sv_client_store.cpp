// server/sv_client.cpp, server_mp/sv_main_mp.cpp and server/sv_migration.cpp (CoDMPServer_PC: sv_client.obj,
// sv_main_mp.obj, sv_migration.obj), the Store build's functions: the clients' stats, commands for them and whether this
// machine is a good host.
#ifdef T6_STORE
#define T6_SOURCE "server/sv_client.cpp"

#include "client_mp/party_local.h"
#include "ddl/ddl.h"
#include "ddl/ddl_state.h"
#include "live/live_stats_store.h"
#include "qcommon/com_gamemodes_store.h"
#include "qcommon/msg_write_store.h"
#include "server/server.h"
#include "t6_static.h"
#include "universal/com_files_store.h"

extern const dvar_t *com_maxclients;
int DDL_AssociateBuffer(unsigned char *buffer, int len, const ddlDef_t *ddlDef, const char *ddlFileName,
	const char *ddlArchiveFileName);
const char *FS_GetMapBaseName(const char *mapname);
bool Com_IsAddonMap(const char *mapName, const char **pBaseMapName);
enum { STAT_PACKETS_RECEIVED = 41 };

// 006E51E0  server/sv_client.cpp:160 (1403C9E00): marks the bytes a stat is in as changed, a bit each. The words of the
// marks start at an odd half word.
void SV_CacheClientStatChange(ClientNum_t clientNum, ddlState_t *searchState)
{
	const int offset = searchState->absoluteOffset;
	const int endBit = offset + searchState->member->size / searchState->member->arraySize;
	const int endByte = endBit % 8 ? endBit / 8 + 1 : endBit / 8;
	for (int byte = offset / 8; byte < endByte; ++byte)
		((unsigned int *)svs.clients[clientNum].modifiedStatBytes)[byte >> 5] |= 1u << (byte & 0x1F);
	svs.clients[clientNum].statsModified = 1;
}

// 006F27B0  server_mp/sv_main_mp.cpp:3195 (1403D9010): the team goes to the player's place in the lobby
void SV_SetAssignedTeam(ClientNum_t clientNum, int team)
{
	if (Com_GameMode_IsMode(GAMEMODE_LOCAL_SPLITSCREEN) || svs.clients[clientNum].bIsTestClient)
		return;
	const unsigned long long xuid = g_serverSession.dyn.users[clientNum].xuid;  // Session_GetXuid
	if (!xuid)
		return;
	for (int i = 0; i < MAX_PARTY_MEMBERS; ++i)  // Party_SetAssignedTeam, with Party_FindMemberByXUID
	{
		PartyMember &member = g_lobbyData.partyMembers[i];
		if (member.status < 2 || member.player != xuid)
			continue;
		member.teamInfo.team = team;
		member.teamInfo.switchTeam = team;
		member.teamInfo.switchTeamTime = 0;
		return;
	}
}

// server_mp/sv_main_mp.cpp (1403D7C70): most of at least three players are 400 ms or more away
bool SV_DoISuckAsHost()
{
	int near = 0;
	int far = 0;
	const int maxClients = Store_DvarGetInt(com_maxclients);
	for (int i = 0; i < maxClients; ++i)
	{
		const client_t &client = svs.clients[i];
		if (client.header.state != 5 || client.header.netchan.remoteAddress.type != NA_IP)
			continue;
		if (client.ping < 400)
			++near;
		else
			++far;
	}
	return near + far > 2 && near < far;
}

// 006E5540  server/sv_client.cpp:316 (1403CA0E0): 0 until all of the client's stats are here, and when they aren't
// stats.ddl's
int SV_GetClientStat(ClientNum_t clientNum, ddlState_t *searchState, ddlValue_t *value)
{
	client_t &client = svs.clients[clientNum];
	if (client.statPacketsReceived != (1ull << STAT_PACKETS_RECEIVED) - 1 || client.header.state < 2)
		return 0;
	if (!client.statsValidated)
	{
		if (!DDL_AssociateBuffer(client.stats, sizeof(client.stats), store_playerStatsSchema, nullptr, nullptr))
			return 0;
		svs.clients[clientNum].statsValidated = 1;
	}
	return DDL_GetValue(searchState, value, client.stats);
}

// 006EC2E0  server/sv_game.cpp:915 (1403D1900)
int SV_MapExists(const char *name)
{
	const char *mapname = FS_GetMapBaseName(name);
	Com_IsAddonMap(mapname, &mapname);
	char fullpath[256];
	Com_sprintf(fullpath, sizeof(fullpath), "maps/mp/%s.d3dbsp", mapname);  // Com_GetBspFilename
	// FS_ReadFile without a buffer, inlined: only whether the file is there
	if (!fullpath[0])
		Com_Error(ERR_FATAL, "\x15" "FS_ReadFile with empty name\n");
	const FsThread thread = FS_GetCurrentThread();
	long long file = 0;
	int length = -1;
	if (thread != FS_THREAD_INVALID)
	{
		length = FS_FOpenFileReadForThread(fullpath, &file, thread);
		if (file)
			FS_FCloseFile((int)file);
		else
			length = -1;
	}
	return length >= 0;
}

void SV_AddModifiedStats(ClientNum_t clientNum);
void SV_UpdateServerCommandsToClient(client_t *client, msg_t *msg);

// 006F7240  server/sv_snapshot.cpp:1092 (1403DC0E0): a client's next message, in a buffer or the one of its channel.
// While that one is still being sent there is none, which the server asserts can't happen here.
void SV_BeginClientSnapshot(client_t *client, msg_t *msg, unsigned char *buffer, int bufferSize)
{
	SV_AddModifiedStats((ClientNum_t)(client - svs.clients));
	if (!buffer)
	{
		if (!client->header.netchan.unsentFragments)  // Netchan_BorrowBuffer, inlined
		{
			buffer = client->header.netchan.unsentBuffer;
			client->header.netchan.unsentOnLoan = 1;
		}
		bufferSize = 0x10000;
	}
	MSG_Init(msg, buffer, bufferSize);
	msg->lastEntityRef = -1;  // MSG_ClearLastReferencedEntity
	MSG_WriteLong(msg, client->lastClientCommand);
	if (client->header.state == 1 || client->header.state == 5)
		SV_UpdateServerCommandsToClient(client, msg);
}
#endif
