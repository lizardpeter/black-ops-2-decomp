// demo/demo_recording.cpp (CoDMPServer_PC: demo_recording.obj)
#define T6_SOURCE "demo/demo_recording.cpp"
#ifdef T6_STORE
#include <string.h>

#include "demo/demo.h"
#include "demo/demo_bits.h"
#include "server/server.h"

extern SnapshotInfo_s demo_defaultSnapInfo;
extern playerState_s demo_defaultPlayerState;
void MSG_WriteDeltaPlayerstate(SnapshotInfo_s *snapInfo, msg_t *msg, int time, const playerState_s *from,
                               const playerState_s *to);

namespace
{
enum
{
	CS_ACTIVE = 5,
	SESS_STATE_SPECTATOR = 2,
	SESS_STATE_INTERMISSION = 3,
	PM_DEAD = 10,
};

// 0091CC60  demo/demo_recording.cpp:510. Inlined in the Store build.
bool Demo_IsInFinalKillcam()
{
	for (int i = 0; i < demo.header.maxClients; ++i)
	{
		const client_t *cl = &svs.clients[i];
		if (cl->header.state >= CS_ACTIVE && cl->gentity->client->forceSpectatorClient < 0)
			return false;
	}
	return true;
}

bool IsSpectator(int state)
{
	return state == SESS_STATE_SPECTATOR || state == SESS_STATE_INTERMISSION;
}
}

// 1405F2230  demo/demo_recording.cpp:993. The Store folds liveStreamNoDelta to false (B0805). The previous
// snapshot controls which state is sent. Only the current HUD is refreshed on the archived spectator path.
void Demo_WritePlayerStates(msg_t *msg, bool liveStreamNoDelta)
{
	(void)liveStreamNoDelta;
	const bool isFinalKillcam = Demo_IsInFinalKillcam();
	for (int i = 0; i < demo.header.maxClients; ++i)
	{
		const client_t *cl = &svs.clients[i];
		if (cl->header.state != CS_ACTIVE || !level.clients)
		{
			MSG_WriteBitInline(msg, false);
			continue;
		}
		playerState_s &snapshot = demo.snapshot.ps[i];
		playerState_s prevPS = snapshot;
		MSG_WriteBitInline(msg, true);
		const bool spectator = IsSpectator(demo.playerSessionState[i]);
		playerState_s tempPS;
		if ((spectator && snapshot.pm_type >= PM_DEAD) || isFinalKillcam)
		{
			tempPS = snapshot;
			tempPS.eFlags |= 2;
			tempPS.stats[3] = 12;
			if (cl->gentity->client->archiveTime <= 0 && !isFinalKillcam)
				memcpy(tempPS.hud.current, level.clients[i].ps.hud.current, sizeof(tempPS.hud.current));
		}
		else if (spectator)
		{
			tempPS = demo_defaultPlayerState;
			tempPS.origin = demo.intermissionPointOrigin;
			tempPS.viewangles = demo.intermissionPointAngles;
			tempPS.eFlags |= 2;
			tempPS.pm_type = PM_SPECTATOR;
			tempPS.stats[3] = 13;
			tempPS.clientNum = i;
		}
		else
		{
			tempPS = level.clients[i].ps;
			tempPS.stats[3] = snapshot.pm_type < PM_DEAD ? 14 : 12;
		}

		MSG_WriteDeltaPlayerstate(&demo_defaultSnapInfo, msg, svsHeader.time, &prevPS, &tempPS);
		if (IsSpectator(demo.playerSessionState[i]) || snapshot.pm_type >= PM_DEAD)
			snapshot = tempPS;
		else
			snapshot = level.clients[i].ps;
	}
}
#endif
