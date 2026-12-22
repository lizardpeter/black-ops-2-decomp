// cgame_mp/cg_predict_mp.cpp (CoDMPServer_PC: cg_predict_mp.obj)
//
// Client-side prediction: each frame the newest snapshot's player state is moved forward through every command the
// server hasn't run yet. So far CG_PredictPlayerState_Internal, Store builds.
#define T6_ASSERT_DIR "c:\\t6\\code\\src\\cgame_mp\\"
#define T6_ASSERT_FILE T6_ASSERT_DIR "cg_predict_mp.cpp"
#define T6_SOURCE "cgame_mp/cg_predict_mp.cpp"
#ifdef T6_STORE

#include "bgame/bg_pmove_store.h"
#include "cgame_mp/cg_local_mp.h"
#include "client/client.h"
#include "demo/demo.h"
#include "universal/dvar.h"

#include <math.h>
#include <string.h>

struct centity_t;
extern pmove_t cg_pmove[1];
extern int cg_itemEntityCount;
extern centity_t *cg_itemEntities[512];
extern const dvar_t *cg_nopredict;
extern const dvar_t *cg_viewZSmoothingMin;
extern const dvar_t *cg_viewZSmoothingMax;
extern const dvar_t *cg_viewZSmoothingTime;

void CG_InterpolatePlayerState(LocalClientNum_t localClientNum, int grabAngles);
void CG_InterpolatePlayerStateViewAngles(LocalClientNum_t localClientNum, playerState_s *out);
void CG_TouchItem(LocalClientNum_t localClientNum, centity_t *cent);
bool CG_Vehicle_UsingVehicle(LocalClientNum_t localClientNum, int clientNum);
bool CG_Vehicle_UsingRemoteControlVehicle(LocalClientNum_t localClientNum, int clientNum);
void CG_Vehicle_SeatTransformForPlayer(LocalClientNum_t localClientNum, int clientNum, vec3_t *origin, vec3_t *angles);
void Demo_FreeCameraMove(LocalClientNum_t localClientNum, usercmd_s *cmd);
void BG_AdjustPositionForMover(unsigned char handler, LocalClientNum_t localClientNum, int moverNum, int fromTime,
                               int toTime, vec3_t *origin, vec3_t *angles);
void CL_SetStance(LocalClientNum_t localClientNum, StanceState stance);

// 00910F60  demo/demo_playback.cpp:2627 (inlined)
static inline bool Demo_IsCreatingHighlightReelKillcam()
{
	return Demo_IsPlaying() && demo.playbackInited && (demo.playbackMode >> 1 & 1) != 0
	       && demo.playback->creatingHighlightReelKillcam;
}

// client_mp/cl_cgame_mp.cpp (inlined): a turning vehicle seat turns a command still to be predicted
static inline void CL_AdjustUserCmdAngles(LocalClientNum_t localClientNum, int cmdNumber, const float *delta)
{
	clientActive_t *cl = CL_GetLocalClientGlobals(localClientNum);
	if (cmdNumber > cl->cmdNumber)
		Com_Error(ERR_DROP, "\x15" "CL_AdjustUserCmdAngles: %i >= %i", cmdNumber, cl->cmdNumber);
	if (cmdNumber <= cl->cmdNumber - 128)
		return;
	usercmd_s *cmd = &cl->cmds[cmdNumber & 0x7F];
	for (int i = 0; i < 3; ++i)
		cmd->angles[i] = (int)(delta[i] * (65536.0f / 360.0f) + (float)cmd->angles[i]) & 0xFFFF;
}

// 00483550  cgame_mp/cg_predict_mp.cpp:145 (inlined)
static inline void CG_TouchItemPrediction(LocalClientNum_t localClientNum)
{
	if ((unsigned int)cgArray->predictedPlayerState.pm_type >= 2)
		return;
	for (int i = 0; i < cg_itemEntityCount; ++i)
		CG_TouchItem(localClientNum, cg_itemEntities[i]);
}

static inline void CopyVec3(vec3_t *to, const vec3_t *from)
{
	to->v[0] = from->v[0];
	to->v[1] = from->v[1];
	to->v[2] = from->v[2];
}

// 004846E0  cgame_mp/cg_predict_mp.cpp:569
// Store MP 140123A90, ZM 1401260D0. The Store fixes cg_errorDecay at 100 ms and drops cg_synchronousClients, cg_showmiss
// and the prints; watching a film or another player also moves the view with the platform it stands on.
void CG_PredictPlayerState_Internal(LocalClientNum_t localClientNum)
{
	cg_t *cg = cgArray;
	const playerState_s *snapPs = &cg->nextSnap->ps;
	usercmd_s latestCmd;
	latestCmd.button_bits.array[0] = 0;
	latestCmd.button_bits.array[1] = 0;
	const int current = CL_GetLocalClientGlobals(localClientNum)->cmdNumber;

	if (Demo_IsAnyFreeMoveCamera())
	{
		CG_InterpolatePlayerState(localClientNum, 0);
		if (!Demo_IsCreatingHighlightReelKillcam())
		{
			CL_GetUserCmd(localClientNum, current, &latestCmd);
			Demo_FreeCameraMove(localClientNum, &latestCmd);
		}
		return;
	}
	if (cg->demoType != 0 || (snapPs->otherFlags & 2) != 0)
	{
		CG_InterpolatePlayerState(localClientNum, 0);
		const int from = cg->snap->ps.commandTime;
		vec3_t angles;
		CopyVec3(&angles, &cg->predictedPlayerState.viewangles);
		BG_AdjustPositionForMover(0, localClientNum, cg->predictedPlayerState.moverEntityNum,
		                          (int)((float)(cg->nextSnap->ps.commandTime - from) * cg->frameInterpolation + (float)from),
		                          cg->time, &cg->predictedPlayerState.origin, &angles);
		return;
	}
	if (Dvar_GetBool(cg_nopredict))
	{
		CG_InterpolatePlayerState(localClientNum, 1);
		return;
	}

	pmove_t *pm = &cg_pmove[localClientNum];
	playerState_s *predicted = &cg->predictedPlayerState;
	pm->localClientNum = localClientNum;
	pm->handler = 0;
	pm->ps = predicted;
	pm->tracemask = snapPs->pm_type == 5 ? 0x800811 : predicted->pm_type < 10 ? 0x2818011 : 0x810011;
	pm->viewChange = 0.0f;
	pm->viewChangeTime = cg->stepViewStart;

	const int oldest = current - 127;
	usercmd_s oldestCmd;
	if (!CL_GetUserCmd(localClientNum, oldest, &oldestCmd))
		return;
	CL_GetUserCmd(localClientNum, current, &latestCmd);

	// in the air the prediction carries on from the last frame's until the next snapshot
	if (cg->nextSnap->serverTime != cg->lastPlayerStateOverride
	    || (unsigned int)(predicted->groundEntityNum - 0x3FE) > 1)
	{
		memcpy(predicted, snapPs, sizeof(playerState_s));
		cg->lastPlayerStateOverride = cg->nextSnap->serverTime;
	}
	if ((snapPs->eFlags & EF_VEHICLE_DRIVER) != 0 && (unsigned int)(snapPs->vehiclePos - 1) < 4 && snapPs->leanf > 0.0f)
		CopyVec3(&predicted->viewangles, &cg->oldViewangles);
	if (CG_Vehicle_UsingVehicle(localClientNum, snapPs->clientNum)
	    && !CG_Vehicle_UsingRemoteControlVehicle(localClientNum, snapPs->clientNum))
	{
		vec3_t seatAngles;
		CG_Vehicle_SeatTransformForPlayer(localClientNum, snapPs->clientNum, &predicted->origin, &seatAngles);
	}
	if ((predicted->pm_type == 1 || predicted->pm_type == 0xB || (predicted->linkFlags & 4) != 0)
	    && (predicted->eFlags & EF_VEHICLE_DRIVER) == 0)
		CG_InterpolatePlayerState(localClientNum, 0);
	CG_InterpolatePlayerStateViewAngles(localClientNum, predicted);

	if (snapPs->commandTime < latestCmd.serverTime)
	{
		for (int cmdNum = oldest; cmdNum <= current; ++cmdNum)
		{
			CL_GetUserCmd(localClientNum, cmdNum, &pm->cmd);
			if (pm->cmd.serverTime <= predicted->commandTime || pm->cmd.serverTime > latestCmd.serverTime)
				continue;
			if (!CL_GetUserCmd(localClientNum, cmdNum - 1, &pm->oldcmd))
				continue;
			if (predicted->commandTime == cg->oldCommandTime)
			{
				// where the last frame ended: a different place now is an error to fade out over 100 ms
				const float x = cg->oldOrigin.v[0] - predicted->origin.v[0];
				const float y = cg->oldOrigin.v[1] - predicted->origin.v[1];
				const float z = cg->oldOrigin.v[2] - predicted->origin.v[2];
				if (sqrtf(y * y + x * x + z * z) > 0.1f)
				{
					float left = (100.0f - (float)(cg->time - cg->predictedErrorTime)) * 0.01f;
					left = left > 0.0f ? left : 0.0f;
					cg->predictedError.v[0] = left * cg->predictedError.v[0] + x;
					cg->predictedError.v[1] = y + left * cg->predictedError.v[1];
					cg->predictedError.v[2] = z + left * cg->predictedError.v[2];
					cg->predictedErrorTime = cg->oldTime;
				}
			}
			vec3_t before;
			CopyVec3(&before, &pm->ps->delta_angles);
			Pmove(pm);
			playerState_s *ps = pm->ps;
			if ((ps->eFlags & EF_VEHICLE_DRIVER) != 0 && (unsigned int)(ps->vehiclePos - 1) < 4)
			{
				const float turned[3] = {ps->delta_angles.v[0] - before.v[0], ps->delta_angles.v[1] - before.v[1],
				                         ps->delta_angles.v[2] - before.v[2]};
				clientActive_t *cl = CL_GetLocalClientGlobals(localClientNum);
				for (int i = 0; i < 3; ++i)
					cl->viewangles.v[i] = turned[i] + cl->viewangles.v[i];
				for (int i = cmdNum; i <= current; ++i)
					CL_AdjustUserCmdAngles(localClientNum, i, turned);
				CopyVec3(&pm->ps->delta_angles, &before);
			}
			CG_TouchItemPrediction(localClientNum);
		}
	}
	else if (!cg->playerTeleported)
		CopyVec3(&predicted->viewangles, &cg->oldViewangles);

	if ((predicted->pm_flags & 0x400) != 0)
		CL_SetStance(localClientNum, CL_STANCE_STAND);
	if (predicted->cursorHint == 0)
	{
		predicted->cursorHintString = -1;
		predicted->cursorHintEntIndex = 0x3FF;
	}

	// climbing a step: the view follows over cg_viewZSmoothingTime
	const float smoothing = Dvar_GetFloat(cg_viewZSmoothingTime);
	if (pm->viewChange != 0.0f && pm->viewChangeTime != cg->stepViewStart && !cg->playerTeleported && snapPs->pm_type == 0)
	{
		if (Dvar_GetFloat(cg_viewZSmoothingMin) <= fabsf(pm->viewChange))
		{
			float change = 0.0f;
			if ((float)(cg->time - cg->stepViewStart) < smoothing * 1000.0f)
			{
				const int elapsed = pm->viewChangeTime - cg->stepViewStart;
				const int duration = (int)(smoothing * 1000.0f);
				if (elapsed >= 0 && elapsed < duration)
					change = (1.0f - (float)elapsed / (float)duration) * cg->stepViewChange;
			}
			float limit = Dvar_GetFloat(cg_viewZSmoothingMax);
			change += pm->viewChange;
			if (change > 0.0f)
				cg->stepViewChange = change - limit < 0.0f ? change : limit;
			else
				cg->stepViewChange = -limit - change < 0.0f ? change : -limit;
			cg->stepViewStart = pm->viewChangeTime;
			return;
		}
	}
	if ((float)(cg->time - cg->stepViewStart) > smoothing * 1000.0f)
		cg->stepViewChange = 0.0f;
}
#endif
