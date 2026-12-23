// enhanced/server_mp/sv_snapshot_send.cpp: faster snapshots reach the other players of an online session (P0165, B0248;
// Store MP and ZM).
//
// sv_snapshotRate above 20 (P0060) adds snapshot rounds between game frames, but a round skips a player whose
// nextSnapshotTime hasn't come. For the players of an online session who aren't the host, three limits of the original's
// put that at least 50 ms away, whatever the rate:
// - SV_SnapshotRateHeuristic's 100 ms, or 50 with sv_rateBoostingEnabled and upload to spare;
// - SV_RateMsec's 5000 bytes a second, which twenty busy snapshots already pass;
// - a wait of 50 ms for each message past five the player hasn't answered: at 100 a second a round trip of 60 ms is six.
// A LAN session has none of them. A host who raises sv_snapshotRate has chosen to send that much, so while the rate is
// above 20 the first two don't apply, and the third counts time rather than messages: past 250 ms of them (five at 20
// a second) each costs one snapshot's time.
//
// What protects a match is kept: while the host's frames run late (more than sv_rateBoostingSuspendBadFramesCPU of the
// last second's) or most of its players have bad pings, and for sv_rateBoostingRecoverTime seconds after, players are
// sent to as in the original, at 20 a second at most. So is the byte budget of each round. At 20, the default, this is
// the original.
#ifdef T6_STORE
#include "enhanced/snapshot_rate.h"
#include "server/server.h"
#include "universal/dvar.h"

bool SV_DoISuckAsHost();  // 1403D7C70
extern const dvar_t *sv_rateBoostingRecoverTime;
extern const dvar_t *sv_rateBoostingSuspendBadFramesCPU;

namespace
{
// svs + 0xF020: snapshotBoostingSuspendTimeout, badServerFPSCount, which SV_SnapshotRateHeuristic keeps and reads too
struct BoostState
{
	int suspendTimeout;
	int badServerFPSCount;
};
BoostState &Boost()
{
	return *reinterpret_cast<BoostState *>(reinterpret_cast<unsigned char *>(&svs) + 0xF020);
}

bool FastSnapshots()
{
	if (SV_SnapshotRate() <= 20)
		return false;
	BoostState &boost = Boost();
	if (boost.badServerFPSCount > Dvar_GetInt(sv_rateBoostingSuspendBadFramesCPU) || SV_DoISuckAsHost())
	{
		boost.suspendTimeout = svs.time + Dvar_GetInt(sv_rateBoostingRecoverTime) * 1000;
		return false;
	}
	return svs.time >= boost.suspendTimeout;
}

// how long until the player's next snapshot: none (every round), or a snapshot's time for each one past 250 ms of them
// the player hasn't answered, up to a second
int FastSnapshotMsec(const client_t *client)
{
	const int rate = SV_SnapshotRate();
	const int behind =
	    client->header.deltaMessage < 0 ? 0 : client->header.netchan.outgoingSequence - client->header.deltaMessage;
	const int over = behind - rate / 4;
	if (over <= 0)
		return -1;
	const int wait = over * 1000 / rate;
	return wait < 1000 ? wait : 1000;
}
}  // namespace

#define T6_FAST_SNAPSHOTS() FastSnapshots()
#define T6_FAST_SNAPSHOT_MSEC(client) FastSnapshotMsec(client)
#include "../../src/server/sv_snapshot_send_store.cpp"
#endif
