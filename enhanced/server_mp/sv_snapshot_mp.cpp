// enhanced/server_mp/sv_snapshot_mp.cpp: snapshots between game frames (P0060).
//
// SV_SendSnapshotRound is the send part of the Store's SV_SendClientMessages (MP 1403E0DB0: its two client loops,
// 1403E0DB0-1403E10EA, and the antilag position record, 1403E1389-1403E14E3), without its once-a-frame parts: the
// killcam and theater archive (SV_ArchiveSnapshot), the demo snapshot, the bandwidth statistics and their once-a-second
// work. enhanced/server_mp/sv_main_mp.cpp runs it between game frames. It also leaves out the va() the original formats
// for a profiler marker it never uses.
// Store MP only (P0060 is MP only so far).
#if defined(T6_STORE) && !defined(T6_STORE_ZM)
#define T6_SOURCE "server_mp/sv_snapshot_mp.cpp"

#include "server/server.h"
#include "t6_static.h"
#include "universal/dvar.h"

#include <string.h>

int Live_GetNecessaryBandwidth(int maxClients);
void SV_SetServerStaticHeader();
int SV_RateMsec(client_t *client, int msec);
bool SV_Netchan_TransmitNextFragment(client_t *client, netchan_t *chan);
void SV_BuildClientSnapshot(client_t *client);
void SV_AddModifiedStats(ClientNum_t clientNum);
void MSG_InitHuffman();
void SV_UpdateServerCommandsToClient(client_t *client, msg_t *msg);
void SV_WriteSnapshotToClient(client_t *client, msg_t *msg, bool sendFull, bool forceSend);
void SV_EndClientSnapshot(client_t *client, msg_t *msg);

extern const dvar_t *com_maxclients;  // qcommon/common.cpp
extern int msgInit __asm__("t6s@qcommon/msg.cpp@@msgInit");
extern int (*_BigLong)(int) __asm__("t6s@universal/q_shared.cpp@@_BigLong");
extern int lastClientSent __asm__("t6s@server_mp/sv_snapshot_mp.cpp@@lastClientSent");

// The states snapshots go to (1 zombie, 5 active), as SV_SendClientMessages tests them
static inline bool SV_SnapshotState(int state)
{
	return state == 1 || state == 5;
}

// The antilag position record (SV_SendClientMessages' end, from the server's): each client's state, and, for a linked
// entity that isn't broadcast to all, linked to another or a bot's special case, where it is and faces
static void SV_ArchiveClientsPositions(int count, int start)
{
	clientsPositionArchive_t *entry = &sv.clientsPositionArchive[sv.nextClientsPositionArchive];
	entry->time = svs.time;
	memset(entry->valid, 0, sizeof(entry->valid));
	memset(entry->flags, 0, sizeof(entry->flags));
	for (int i = 0; i < count; ++i)
	{
		const int index = (i + start) % count;
		const client_t *client = &svs.clients[index];
		unsigned char flags = (unsigned char)client->header.state;
		entry->flags[index] = flags;
		if (client->header.state < 3)
		{
			entry->flags[index] = flags | 0x10;
			continue;
		}
		const gentity_t *ent = client->gentity;
		if (!ent)
		{
			entry->flags[index] = flags | 0x20;
			continue;
		}
		if (!ent->r.linked)
		{
			entry->flags[index] = flags | 0x30;
			continue;
		}
		if (ent->r.broadcastTime == 0 && !(ent->s.clientLinkInfo.flags & 1))
		{
			if (ent->r.svFlags & 1)
			{
				entry->flags[index] = flags | 0x40;
				continue;
			}
			if (ent->r.svFlags & 0x80)
			{
				entry->flags[index] = flags | 0x50;
				continue;
			}
		}
		entry->positions[index] = ent->s.lerp.pos.trBase;
		entry->angles[index] = ent->s.lerp.apos.trBase;
		entry->valid[index] = true;
	}
	if ((unsigned int)(sv.nextClientsPositionArchive + 1) >= 100)
		sv.nextClientsPositionArchive = 0;
	else
		++sv.nextClientsPositionArchive;
}

// P0060: one snapshot round at svs.time, as the Store's SV_SendClientMessages sends one (see the top of the file).
// Name made up. With com_maxclients unset the original divides by zero; this sends nothing instead.
void SV_SendSnapshotRound()
{
	sv.bpsTotalBytes = 0;
	sv.ubpsTotalBytes = 0;
	bool startClient[18] = {};
	if (!com_maxclients)
	{
		SV_SetServerStaticHeader();
		return;
	}
	const int count = Dvar_GetInt(com_maxclients);
	const int budget = Live_GetNecessaryBandwidth(count) / 160;
	const int start = (lastClientSent + 1) % count;
	for (int i = 0; i < count; ++i)
	{
		const int index = (i + start) % count;
		client_t *client = &svs.clients[index];
		const int state = client->header.state;
		if ((state & ~2) == 0 || svs.time < client->nextSnapshotTime)
			continue;
		if (client->bIsTestClient && client->header.netchan.remoteAddress.type == NA_BOT)
			continue;
		if (sv.bpsTotalBytes > budget)
			break;
		if (client->header.netchan.unsentFragments)
		{
			if (client->header.netchan.remoteAddress.type == NA_LOOPBACK)
				client->nextSnapshotTime = svs.time - 1;
			else
				client->nextSnapshotTime = SV_RateMsec(client, 0) + svs.time +
				                           client->header.netchan.lowest_send_count * 50;
			client->lastSnapshotTime = svs.time;
			SV_Netchan_TransmitNextFragment(client, &client->header.netchan);
			lastClientSent = index;
			continue;
		}
		startClient[index] = true;
		if (sv.bpsTotalBytes < budget && SV_SnapshotState(state))
			SV_BuildClientSnapshot(client);
	}
	SV_SetServerStaticHeader();
	bool budgetLasted = true;
	for (int i = 0; i < count; ++i)
	{
		const int index = (i + start) % count;
		client_t *client = &svs.clients[index];
		if (!startClient[index])
			continue;
		if (sv.bpsTotalBytes >= budget)
		{
			budgetLasted = false;
			break;
		}
		lastClientSent = index;
		// SV_BeginClientSnapshot, inlined: the stats, the channel's buffer (Netchan_BorrowBuffer: none while fragments
		// are pending), MSG_Init and MSG_WriteLong of the last client command, then the server commands
		SV_AddModifiedStats((ClientNum_t)index);
		unsigned char *buffer = nullptr;
		if (!client->header.netchan.unsentFragments)
		{
			buffer = client->header.netchan.unsentBuffer;
			client->header.netchan.unsentOnLoan = 1;
		}
		if (!msgInit)
			MSG_InitHuffman();
		msg_t msg = {};
		msg.data = buffer;
		msg.maxsize = 0x10000;
		msg.lastEntityRef = -1;
		*(int *)(msg.data + msg.cursize) = _BigLong(client->lastClientCommand);
		msg.cursize = 4;
		if (SV_SnapshotState(client->header.state))
			SV_UpdateServerCommandsToClient(client, &msg);
		if (SV_SnapshotState(client->header.state))
			SV_WriteSnapshotToClient(client, &msg, true, true);
		SV_EndClientSnapshot(client, &msg);
	}
	if (budgetLasted && sv.bpsTotalBytes < budget)
		lastClientSent = -1;
	SV_ArchiveClientsPositions(count, start);
}
#endif
