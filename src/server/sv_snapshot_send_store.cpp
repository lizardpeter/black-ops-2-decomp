// server/sv_snapshot.cpp and server_mp/sv_snapshot_mp.cpp, Store build (t6mp_msstore, t6zm_msstore): a message sent to
// a client, and when their next one is due. The enhanced build compiles it too (enhanced/server_mp/sv_snapshot_send.cpp,
// P0165), with its own answer to when.
#ifdef T6_STORE
#define T6_SOURCE "server/sv_snapshot.cpp"

#include "server/server.h"
#include "universal/dvar.h"

#include <string.h>

#ifndef T6_FAST_SNAPSHOTS
#define T6_FAST_SNAPSHOTS() false
#define T6_FAST_SNAPSHOT_MSEC(client) 0
#endif

int MSG_WriteBitsCompress(bool trainHuffman, const unsigned char *from, int fromSize, unsigned char *to);  // 1403AEEF0
bool Netchan_Transmit(netchan_t *chan, int length, const unsigned char *data, bool reliable);              // 1403B2CD0
void SV_DropClient(client_t *client, const char *reason, bool tellThem);                                   // 1403CCE00
bool SV_Netchan_TransmitNextFragment(client_t *client, netchan_t *chan);
int SV_SnapshotRateHeuristic();  // 1403DBAE0
int SV_RateMsec(client_t *client, int msgSize);
bool Com_IsDedicatedServer();
int Sys_Milliseconds();

extern unsigned char svCompressedBuf[0x20000];             // 1444C28A0
extern const dvar_t *sv_onlineHostSnapshotRateThrottled;  // 1420FA550
extern int store_sessionModeFlags;                        // 143ED9A14: 2 a LAN session, 4 an online one

namespace
{
constexpr int SESSION_SYSTEMLINK = 2, SESSION_ONLINE = 4;
constexpr int CS_ZOMBIE_TO_PRIMED = 3, CS_CLIENT_ACTIVE = 5;

// client_t.frames (0x5818): what a sent snapshot is kept as, as far as this file uses it
struct clientSnapshot_t
{
	unsigned char unknown0[0x2A14];  // ps ..
	int first[3];                    // where its records start in the snapshot rings
	int unknown2A20;
	int messageSent;
	int messageAcked;
	int messageSize;
	unsigned char unknown2A30[0x10];
};
static_assert(sizeof(clientSnapshot_t) == 0x2A40, "clientSnapshot_t");
static_assert(__builtin_offsetof(clientSnapshot_t, messageSent) == 0x2A24, "clientSnapshot_t.messageSent");

clientSnapshot_t &FrameFor(client_t *client)
{
	auto *const frames = reinterpret_cast<clientSnapshot_t *>(reinterpret_cast<unsigned char *>(client) + 0x5818);
	return frames[svs.packetBackupMask & client->header.netchan.outgoingSequence];
}
const char *DropReason(const client_t *client)
{
	return *reinterpret_cast<const char *const *>(reinterpret_cast<const unsigned char *>(client) + 0x740);
}
int Rate(const client_t *client)
{
	return *reinterpret_cast<const int *>(reinterpret_cast<const unsigned char *>(client) + 0x2FC28);
}
const int *NextRecords()  // svs + 0xBC0: the snapshot rings' next records, as clientSnapshot_t.first
{
	return reinterpret_cast<const int *>(reinterpret_cast<const unsigned char *>(&svs) + 0xBC0);
}

// 006F6DD0  SV_AdjustRateForClient (inlined in the Store): how long until the next one. Only a LAN session's players and
// the host's own (unless sv_onlineHostSnapshotRateThrottled) get it as soon as SV_RateMsec says; the others wait for
// SV_SnapshotRateHeuristic's 100 or 50 ms, and longer when they are more than five messages behind.
int SV_AdjustRateForClient(client_t *client, int rateMsec)
{
	if (client->header.state <= CS_ZOMBIE_TO_PRIMED)
		return 1000;
	if ((store_sessionModeFlags & SESSION_SYSTEMLINK) ||
	    (client->header.netchan.remoteAddress.type == NA_LOOPBACK &&
	     (!(store_sessionModeFlags & SESSION_ONLINE) || !sv_onlineHostSnapshotRateThrottled ||
	      !Dvar_GetBool(sv_onlineHostSnapshotRateThrottled))))
	{
		client->header.rateDelayed = 0;
		return rateMsec;
	}
	if (T6_FAST_SNAPSHOTS())
	{
		client->header.rateDelayed = 0;
		return T6_FAST_SNAPSHOT_MSEC(client);
	}
	if (rateMsec > 100)
		client->header.rateDelayed = 1;
	else
	{
		client->header.rateDelayed = 0;
		rateMsec = SV_SnapshotRateHeuristic();
	}
	const int behind =
	    client->header.deltaMessage < 0 ? 0 : client->header.netchan.outgoingSequence - client->header.deltaMessage;
	const int wait = (behind - 5) * 50;
	if (rateMsec < wait)
		rateMsec = wait;
	return rateMsec < 1000 ? rateMsec : 1000;
}
}  // namespace

// 006FD7F0  server_mp/sv_snapshot_mp.cpp (Store MP 1403E0CA0, ZM 1403E0E10): the milliseconds a client's rate asks to
// wait for what it was sent in the last second (at most 5000 bytes a second), or -1: none, always on a dedicated
// server, in a LAN session and for the host's own player.
int SV_RateMsec(client_t *client, int)
{
	if (Com_IsDedicatedServer() || (store_sessionModeFlags & SESSION_SYSTEMLINK) ||
	    client->header.netchan.remoteAddress.type == NA_LOOPBACK)
		return -1;
	if (T6_FAST_SNAPSHOTS())
		return -1;
	const int now = Sys_Milliseconds();
	int rate = Rate(client);
	if (rate > 5000)
		rate = 5000;
	int bytes = 0;
	const int newest = client->header.netchan.outgoingSequence;
	auto *const frames = reinterpret_cast<clientSnapshot_t *>(reinterpret_cast<unsigned char *>(client) + 0x5818);
	for (int i = 0; i < svs.packetBackupCount && i < newest; ++i)
	{
		const clientSnapshot_t &frame = frames[svs.packetBackupMask & (newest - i)];
		if (frame.messageSize > 0 && frame.messageSent <= now - 1000)
			break;
		bytes += frame.messageSize + 48;  // the packet's headers
	}
	const int msec = (bytes - rate) * 1000 / rate;
	return msec < 0 ? -1 : msec;
}

// 006F6F30  server/sv_snapshot.cpp:927 (Store MP 1403DBE50, ZM 1403DBFD0). The Store also clears the client's next frame
// once the message is out whole.
void SV_SendMessageToClient(msg_t *msg, client_t *client, bool reliable)
{
	memcpy(svCompressedBuf, msg->data, 4);
	const int size = MSG_WriteBitsCompress(client->header.state == CS_CLIENT_ACTIVE, msg->data + 4, msg->cursize - 4,
	                                       svCompressedBuf + 4) + 4;
	netchan_t *const chan = &client->header.netchan;
	if (chan->unsentBuffer == msg->data)  // Netchan_ReturnBuffer
		chan->unsentOnLoan = 0;
	if (DropReason(client))
		SV_DropClient(client, DropReason(client), true);
	{
		clientSnapshot_t &frame = FrameFor(client);
		frame.messageSize = size;
		const int now = Sys_Milliseconds();
		frame.messageAcked = -1;
		frame.messageSent = now;
	}
	Netchan_Transmit(chan, size, svCompressedBuf, reliable);
	if (!chan->unsentFragments)
	{
		clientSnapshot_t &frame = FrameFor(client);
		memset(&frame, 0, sizeof(frame));
		for (int i = 0; i < 3; ++i)
			frame.first[i] = NextRecords()[i];
	}
	if (msg->flush && chan->unsentFragments)
	{
		if (reliable)
		{
			const int count = chan->lowest_send_count;
			while (client->header.state && count == chan->lowest_send_count)
				SV_Netchan_TransmitNextFragment(client, chan);
		}
		else
		{
			while (client->header.state && chan->unsentFragments)
				SV_Netchan_TransmitNextFragment(client, chan);
		}
		client->nextSnapshotTime = SV_RateMsec(client, size) + svs.time;
		client->lastSnapshotTime = svs.time;
		return;
	}
	client->nextSnapshotTime = SV_AdjustRateForClient(client, SV_RateMsec(client, size)) + svs.time;
	client->lastSnapshotTime = svs.time;
	sv.bpsTotalBytes += size;
}
#endif
