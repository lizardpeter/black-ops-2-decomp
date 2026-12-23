// bgame/bg_mover.cpp (CoDMPServer_PC: bg_mover.obj)
//
// Moving platforms during a player's movement: AdjustMovers puts them where they are at the command's time and
// RestoreMovers puts them back. Store builds.
#ifdef T6_STORE

#include "cgame/cg_local.h"
#include "cgame_mp/cg_local_mp.h"
#include "game_mp/g_local_mp.h"
#include "bgame/bg_pmove_store.h"
#include "t6_static.h"

T6_GLOBAL int sv_movers[64];  // entity numbers
T6_GLOBAL int sv_moversCount;
T6_GLOBAL vec3_t sv_movers_origin_backup[64];
T6_GLOBAL vec3_t sv_movers_angles_backup[64];
T6_GLOBAL vec3_t cl_movers_origin_backup[64];
T6_GLOBAL vec3_t cl_movers_angles_backup[64];

void SV_LinkEntity(gentity_t *ent);
void CG_LinkEntity(LocalClientNum_t localClientNum, int entityNum);

// 00981760  bg_mover.cpp:579 (1406F5110)
void RestoreMovers(unsigned char handler, LocalClientNum_t localClientNum, bool doLink)
{
	if (handler == PMOVE_HANDLER_SERVER)
	{
		va("RestoreMovers %i", sv_moversCount);  // a profiler's event name; the profiler is compiled out
		for (int i = 0; i < sv_moversCount; ++i)
		{
			gentity_t *ent = &g_entities[sv_movers[i]];
			if (!ent->r.inuse)
				continue;
			ent->currentOrigin = sv_movers_origin_backup[i];
			ent->currentAngles = sv_movers_angles_backup[i];
			if (doLink)
				SV_LinkEntity(ent);
		}
		return;
	}
	const cg_t *cgameGlob = cgArray;
	va("RestoreMovers %i", cgameGlob->moversCount);
	for (int i = 0; i < cgameGlob->moversCount; ++i)
	{
		const int entityNum = cgameGlob->movers[i];
		centity_t *cent = CG_GetEntity(localClientNum, entityNum);
		cent->poseOrigin = cl_movers_origin_backup[i];
		cent->poseAngles = cl_movers_angles_backup[i];
		if (doLink)
			CG_LinkEntity(localClientNum, entityNum);
	}
}
#endif
