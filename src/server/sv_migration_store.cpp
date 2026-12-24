// server/sv_migration.cpp and server_mp/sv_client_mp.cpp (CoDMPServer_PC: sv_migration.obj, sv_client_mp.obj), the Store
// build's functions: the old host's side of a host migration.
#ifdef T6_STORE
#define T6_SOURCE "server/sv_migration.cpp"

#include "qcommon/qcommon.h"
#include "server/server.h"
#include "t6_static.h"
#include "universal/dvar.h"
#include "universal/q_shared.h"

enum { MIGRATION_BLOCK_SIZE = 1200 };

enum MigrationClientState
{
	CSTATE_WAITFORRATING = 1,
	CSTATE_MIGRATING = 2,
};
enum MigrationState
{
	MSTATE_HEADER = 2,
	MSTATE_SAVE = 3,
};

struct MigrationClient
{
	MigrationClientState state;
	int attempts;
	int msgTimeout;
	int rating;
	int nextSendTime;
};

struct MigrationBlock  // Block in the PDB
{
	int num;  // -1: none
	int size;
	int nextSendTime;
};

struct MigrationGlobals
{
	MigrationState state;
	MigrationClient clients[18];
	MigrationBlock window[32];
	ClientNum_t newHost;
	int totalSize;
	int block;
	unsigned int windowIndex;
	bool active;
	int blocksPerFrame;
	int migrationCount;
	int migrationTime;
	char reason[64];
	int giveUpTime;
	int startTime;
};
static_assert(sizeof(MigrationGlobals) == 0x354, "MigrationGlobals");

T6_STATIC MigrationGlobals migGlob T6_AT("", "migGlob");
extern int store_migrationSaveSize;  // name made up: the size in the header of the save that migrates
extern const dvar_t *com_maxclients;
extern CmdArgs sv_cmd_args;
void SV_UserinfoChanged(client_t *cl);
void ClientUserinfoChanged(ClientNum_t clientNum);

// 006F5DF0  server/sv_migration.cpp:998 (1403DB060): "mrate", how good a host this client would be. One who can't hear
// everybody that is in the game would be none.
void HandleRatingMsg(ClientNum_t clientNum, msg_t *msg)
{
	MigrationClient &client = migGlob.clients[clientNum];
	if (client.state != CSTATE_WAITFORRATING)
		return;
	client.state = CSTATE_MIGRATING;
	client.rating = MSG_ReadLong(msg);
	const int connectivity = MSG_ReadLong(msg);
	if (connectivity == -1)
		return;
	const int maxClients = Dvar_GetInt(com_maxclients);
	for (int i = 0; i < maxClients; ++i)
	{
		if (migGlob.clients[i].state && !(connectivity & (1 << (i & 0x1F))) && svs.clients[i].header.state > 4)
			client.rating = 0;
	}
}

// 006F5FC0  server/sv_migration.cpp:1090 (1403DB240, with the server's SendSave inlined): "mhack", the new host has the
// save's header, and gets its blocks
void HandleHeaderAckMsg(ClientNum_t clientNum, msg_t *msg)
{
	if (clientNum != migGlob.newHost || migGlob.clients[clientNum].state != CSTATE_MIGRATING ||
		migGlob.state != MSTATE_HEADER)
		return;
	migGlob.state = MSTATE_SAVE;
	migGlob.totalSize = store_migrationSaveSize;
	migGlob.windowIndex = 0;
	migGlob.block = 0;
	do
	{
		MigrationBlock &block = migGlob.window[migGlob.block];
		block.num = migGlob.block;
		block.size = migGlob.totalSize < (migGlob.block + 1) * MIGRATION_BLOCK_SIZE
			? migGlob.totalSize % MIGRATION_BLOCK_SIZE
			: MIGRATION_BLOCK_SIZE;
		if (!block.size)
			block.num = -1;
		block.nextSendTime = 0;
		++migGlob.block;
	} while (migGlob.block < 32);
}

// 006E88A0  server_mp/sv_client_mp.cpp:3178 (1403CF230)
void SV_UpdateUserinfo_f(client_t *cl)
{
	// SV_Cmd_Argc and SV_Cmd_Argv, inlined
	const int nesting = sv_cmd_args.nesting;
	I_strncpyz(cl->userinfo, sv_cmd_args.argc[nesting] < 2 ? "" : sv_cmd_args.argv[nesting][1], sizeof(cl->userinfo));
	SV_UserinfoChanged(cl);
	ClientUserinfoChanged((ClientNum_t)(cl - svs.clients));
}
#endif
