// demo/demo_playback.cpp (CoDMPServer_PC: demo_playback.obj), Store playback and player switching.
#ifdef T6_STORE
#include <string.h>

#include "t6_static.h"
#include "cgame_mp/cg_local_mp.h"
#include "client/client.h"
#include "demo/demo.h"
#include "universal/dvar.h"

extern const dvar_t *demo_client;
extern const dvar_t *cg_fov;
void EndShellShock(LocalClientNum_t localClientNum);
void CG_ResetLowHealthOverlay(cg_t *cgameGlob);
void CG_MenuShowNotify(LocalClientNum_t localClientNum, int menuToShow);
float Demo_GetInterpolatedTimeScaleForDollyCamMarker(LocalClientNum_t localClientNum, int marker);
void Demo_TagPlayers(LocalClientNum_t localClientNum, demoTaggedPlayers *taggedPlayers);

// Com_SetTimeScale inlined into Demo_SetTimeScale.
#define T6_SOURCE "qcommon/common.cpp"
T6_STATIC float com_codeTimeScale T6_AT("", "com_codeTimeScale");
#undef T6_SOURCE

// 009106E0  demo/demo_playback.cpp:1224 (MP 1405E09F0, ZM 1405E0150)
void Demo_SetupForPlayerSwitch(LocalClientNum_t localClientNum)
{
	cg_t *cgameGlob = CG_GetLocalClientGlobals(localClientNum);
	EndShellShock(localClientNum);
	cgameGlob->v_dmg_time = 1;
	CG_ResetLowHealthOverlay(cgameGlob);
	cgameGlob->refdef.waterSheetingFx.enabled = false;
	cgameGlob->refdef.waterSheetingFx.duration = 0;
	cgameGlob->refdef.electrifiedFx.enabled = false;
	cgameGlob->refdef.electrifiedFx.duration = 0;
	cgameGlob->refdef.flameFx.enabled = false;
	cgameGlob->refdef.flameFx.duration = 0;
	cgameGlob->refdef.poisonFx.curAmountTarget = 0.0f;
	cgameGlob->refdef.poisonFx.curAmount = 0.0f;
	if (demo.playbackInited)
		demo.playback->switchedPlayers = true;
}

// 009107D0  demo/demo_playback.cpp:1296 (MP 1405E0B00, ZM 1405E0260)
// An explicit client number skips the search. Cycling uses the film's maxClients (records/bugs.tsv B0169).
bool Demo_SwitchPlayerInternal(LocalClientNum_t localClientNum, bool reverse, int clientNum, bool forceToLivePlayer)
{
	const int current = Dvar_GetInt(demo_client);
	int next = current;
	if (clientNum >= 0)
	{
		if (current == clientNum)
			return false;
		next = clientNum;
		Demo_SetupForPlayerSwitch(localClientNum);
		Dvar_SetIntFromSource(demo_client, next, DVAR_SOURCE_INTERNAL);
	}
	else
	{
		for (int i = 0; i < demo.header.maxClients; ++i)
		{
			next += reverse ? -1 : 1;
			if (next >= demo.header.maxClients)
				next = 0;
			else if (next < 0)
				next = demo.header.maxClients - 1;

			if (forceToLivePlayer)
			{
				const centity_t *ent = CG_GetEntity(localClientNum, next);
				if (!(ent->packed_bits[0] & 2) || demo.snapshot.ent[next].eType != ET_PLAYER)
					continue;
			}
			else if (demo.snapshot.client[next].clientIndex < 0 || !demo.snapshot.ps[next].commandTime ||
			         demo.snapshot.ps[next].clientNum != next)
				continue;

			if (current != next)
			{
				Demo_SetupForPlayerSwitch(localClientNum);
				Dvar_SetIntFromSource(demo_client, next, DVAR_SOURCE_INTERNAL);
				break;
			}
		}
	}
	// The final index decides success even when an out-of-range start never wraps back to itself (B0850).
	if (current != next)
		CG_GetLocalClientGlobals(localClientNum)->refdef.worldFogSnapTransition = true;
	return current != next;
}

// 00917D30  demo/demo_playback.cpp:7362 (MP 1405ED1A0, ZM 1405ED0B0)
void Demo_SetupPlaybackForClient(LocalClientNum_t localClientNum, playerState_s *ps)
{
	cg_t *cgameGlob = CG_GetLocalClientGlobals(localClientNum);
	const clientActive_t *cl = CL_GetLocalClientGlobals(localClientNum);
	ps->pm_flags &= ~PMF_FROZEN;
	cgameGlob->clientNum = ps->clientNum;
	cgameGlob->weaponSelect = ps->weapon;
	if (ps->weapon.weaponData && ps->weapon.weaponIdx && cl->snap.ps.weapon.weaponData != ps->weapon.weaponData)
	{
		cgameGlob->weaponSelectTime = cgameGlob->time;
		CG_MenuShowNotify(localClientNum, 1);
	}
	cgameGlob->bThirdPerson = false;
	const float fov = Dvar_GetFloat(cg_fov);
	// UCOMISS / JZ also skips the update on an unordered comparison.
	if (fov < demo.playback->fov || fov > demo.playback->fov)
		demo.playback->fov = Dvar_GetFloat(cg_fov);

	if (demo.state == DEMO_STATE_PLAYING && demo.playbackInited &&
	    demo.playback->cameraMode == DEMO_CAMERA_MODE_FREECAM && demo.playback->freeCameraMode == DEMO_FREECAM_MODE_DOLLY &&
	    !demo.header.isDemoClip && demo.playback->clipState != DEMO_CLIP_PREVIEW)
	{
		demoPlayback *playback = demo.playback;
		int marker = 0;  // Demo_GetDollyCamMarkerForTime, inlined
		while (marker < playback->dollyCamMarkerCount && playback->dollyCamMarkers[marker].time < cgameGlob->time)
			++marker;
		if (marker > 0)
		{
			const float timeScale = Demo_GetInterpolatedTimeScaleForDollyCamMarker(localClientNum, marker - 1);
			if (timeScale > 0.0f && (demo.shutdownInProgress || !playback->completed))
			{
				playback->timeScale = timeScale;
				com_codeTimeScale = timeScale;
			}
		}
	}
	if (demo.playbackInited && demo.playback->clipState == DEMO_CLIP_RECORD_CONTINUOUS)
		Demo_TagPlayers(localClientNum, &demo.playback->segments[demo.playback->segmentCount].taggedPlayers);
}

// 00917EE0  demo/demo_playback.cpp:8157 (MP 1405EEF60, ZM 1405EEE70)
// A switch during pause replays the current snapshot for the new player. The copies precede playback setup:
// the ring and predicted state still contain the incoming PMF_FROZEN bit (records/bugs.tsv B0857).
void Demo_UpdateCurrentSnapshot(LocalClientNum_t localClientNum, playerState_s *ps)
{
	clientActive_t *cl = CL_GetLocalClientGlobals(localClientNum);
	cg_t *cgameGlob = CG_GetLocalClientGlobals(localClientNum);
	cgs_t *cgameStatic = cgsArray;
	(void)Dvar_GetInt(demo_client);
	if (ps->weapon.weaponData && ps->weapon.weaponIdx)
		cgameGlob->weaponSelect = ps->weapon;
	if (cl->snap.ps.weapon.weaponData != ps->weapon.weaponData)
	{
		cgameGlob->weaponSelectTime = cgameGlob->time;
		CG_MenuShowNotify(localClientNum, 1);
	}
	memcpy(&cl->snap.ps, ps, sizeof(*ps));
	memcpy(&cgameGlob->predictedPlayerState, ps, sizeof(*ps));
	memcpy(&cl->snapshots[cl->snap.messageNum & cl->packetBackupMask], &cl->snap, sizeof(cl->snap));
	cgameGlob->snap = cgameGlob->nextSnap;
	--cgameStatic->processedSnapshotNum;
	Demo_SetupPlaybackForClient(localClientNum, &cl->snap.ps);
}
#endif
