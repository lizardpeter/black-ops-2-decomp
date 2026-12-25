// client/cl_migration.cpp (CoDMPServer_PC: cl_migration.obj), the Store build's functions: the client's side of a
// change of host.
#ifdef T6_STORE
#define T6_SOURCE "client/cl_migration.cpp"

#include <string.h>

#include "client/client.h"
#include "client_mp/party_local.h"
#include "live/live.h"
#include "qcommon/msg_write_store.h"
#include "t6_static.h"
#include "universal/mem_largelocal.h"
#include "win32/win_shared.h"

// How long each client takes to answer us, while the next host is being picked
struct ClientPing
{
	bool active;
	int ping;
	int nextPingTime;
};
T6_STATIC ClientPing clientPings[18] T6_AT("", "clientPings");

// The server's state as the old host sends it: a header, then the saved game in blocks
#define SAVE_HEADER_SIZE 0x480
#define MIGRATION_BUFFER_SIZE 0x180000
#define SAVE_BLOCK_SIZE 1200
struct SaveGame
{
	unsigned char header[SAVE_HEADER_SIZE];
	unsigned char unknown480[0x8500 - SAVE_HEADER_SIZE];
};
extern SaveGame store_migrationSave;                               // name made up: SaveMemory's migration handle
extern unsigned char g_migrationBuffer[MIGRATION_BUFFER_SIZE];     // qcommon/migration.cpp
extern unsigned char *store_migrationBuffer;                       // name made up: g_migrationBuffer once it's in use
extern int store_migrationBufferSize;                              // name made up

unsigned int LUI_ChecksumContinue(const char *data, int len, unsigned int crc);  // zlib's crc32

// live/live.cpp (inlined): the session of the lobby while the party is in one, else the server's
static inline SessionData *Live_GetCurrentSession()
{
	return Party_InParty(&g_partyData) ? g_partyData.session : &g_serverSession;
}

// 00509420  client/cl_migration.cpp:354 (1401B6400)
void SendToHost(LocalClientNum_t localClientNum, const char *cmd, const unsigned char *data, int len)
{
	LargeLocal buf_large_local(0x800);
	unsigned char *buf = (unsigned char *)buf_large_local.GetBuf();
	msg_t msg;
	MSG_Init(&msg, buf, 0x800);
	const clientConnection_t *clc = CL_GetLocalClientConnection(localClientNum);
	MSG_WriteString(&msg, cmd);
	MSG_WriteShort(&msg, clc->qport);
	if (data)
		MSG_WriteData(&msg, data, len);
	NET_OutOfBandData(clc->netchan.sock, clc->serverAddress, msg.data, msg.cursize);
}

// 005099F0  client/cl_migration.cpp:633 (1401B6DF0): "pinga", a client's answer with the time we sent it
void HandlePingAckMsg(LocalClientNum_t localClientNum, netadr_t from, msg_t *msg)
{
	const unsigned int clientNum = MSG_ReadLong(msg);
	const int time = MSG_ReadLong(msg);
	if (clientNum >= 18 || !Live_GetCurrentSession()->dyn.users[clientNum].registered)
		return;
	int ping = Sys_Milliseconds() - time;
	if (clientPings[clientNum].ping)
		ping = (clientPings[clientNum].ping + ping) / 2;
	clientPings[clientNum].ping = ping;
}

// 00509A50  client/cl_migration.cpp:669 (1401B6EB0): "mhead", the old host's saved game starts
void HandleHeaderMsg(LocalClientNum_t localClientNum, netadr_t from, msg_t *msg)
{
	if (clientUIActives[0].migrationState != CMSTATE_OLDHOSTLEAVING || store_migrationBufferSize)
		return;
	memset(&store_migrationSave, 0, sizeof(store_migrationSave));
	store_migrationBufferSize = sizeof(g_migrationBuffer);
	store_migrationBuffer = g_migrationBuffer;
	memset(g_migrationBuffer, 0xAA, sizeof(g_migrationBuffer));
	MSG_ReadData(msg, store_migrationSave.header, sizeof(store_migrationSave.header));
	SendToHost(localClientNum, "mhack", nullptr, 0);
}

// 00509800  client/cl_migration.cpp:571 (1401B6B00): "mdata", a block of it, answered with its number when its checksum
// is right
void HandleSaveDataMsg(LocalClientNum_t localClientNum, netadr_t from, msg_t *msg)
{
	unsigned char *savebuf = store_migrationBuffer;
	const int savebufSize = store_migrationBufferSize;
	if (clientUIActives[0].migrationState != CMSTATE_OLDHOSTLEAVING || !savebufSize)
		return;
	const int blockNum = MSG_ReadShort(msg);
	const int blockSize = MSG_ReadShort(msg);
	if (blockNum < 0 || (unsigned int)(blockSize - 1) >= SAVE_BLOCK_SIZE ||
		blockNum * SAVE_BLOCK_SIZE + blockSize > savebufSize)
		return;
	unsigned char *block = &savebuf[blockNum * SAVE_BLOCK_SIZE];
	MSG_ReadData(msg, block, blockSize);
	const unsigned int checksum = MSG_ReadLong(msg);
	if (checksum != LUI_ChecksumContinue((const char *)block, blockSize, 0))
		return;
	msg_t outMsg;
	unsigned char buf[4];
	MSG_Init(&outMsg, buf, sizeof(buf));
	MSG_WriteShort(&outMsg, blockNum);
	SendToHost(localClientNum, "mack", outMsg.data, outMsg.cursize);
}

// 00509330  client/cl_migration.cpp:316 (1401B6BF0, with its caller HandlePingMsg): "ping", answered with our number and
// the time it came with
void HandlePingMsg(LocalClientNum_t localClientNum, netadr_t from, msg_t *msg)
{
	const int time = MSG_ReadLong(msg);
	if (time < 0)
		return;
	const SessionData *session = Live_GetCurrentSession();
	if (!session->dyn.sessionHandle)
		return;
	const ControllerIndex_t controllerIndex = Com_LocalClient_GetControllerIndex(localClientNum);
	for (int clientNum = 0; clientNum < 18; ++clientNum)  // Live_GetOurClientNum
	{
		const SessionUser &user = session->dyn.users[clientNum];
		if (!user.registered || user.xuid != s_winUserData[controllerIndex].xuid)
			continue;
		msg_t outMsg;
		unsigned char buf[32];
		MSG_Init(&outMsg, buf, sizeof(buf));
		MSG_WriteString(&outMsg, "pinga");
		MSG_WriteLong(&outMsg, clientNum);
		MSG_WriteLong(&outMsg, time);
		NET_OutOfBandData(clientGameStates[localClientNum].localClientNum == localClientNum
				? clientGameStates[localClientNum].networkID : NS_PACKET,
			from, outMsg.data, outMsg.cursize);
		return;
	}
}
#endif
