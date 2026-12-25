// cgame_mp/cg_killcam.cpp, Store build: the depth of field of the kill cameras. Each comment gives the server's address and
// line and the Store MP's address.
#ifdef T6_STORE
#include "gfx_d3d/r_dof_store.h"
#include "universal/dvar.h"

extern const dvar_t *cg_turretKillCamFarBlurStart;
extern const dvar_t *cg_turretKillCamNearBlur;
extern const dvar_t *cg_turretKillCamFarBlur;
extern const dvar_t *cg_turretKillCamNearBlurStart;
extern const dvar_t *cg_turretKillCamNearBlurEnd;
extern const dvar_t *cg_turretKillCamFarBlurDist;
extern const dvar_t *cg_heliKillCamFarBlurStart;
extern const dvar_t *cg_heliKillCamNearBlur;
extern const dvar_t *cg_heliKillCamFarBlur;
extern const dvar_t *cg_heliKillCamNearBlurStart;
extern const dvar_t *cg_heliKillCamNearBlurEnd;
extern const dvar_t *cg_heliKillCamFarBlurDist;
extern const dvar_t *cg_scriptedKillCamFarBlurStart;
extern const dvar_t *cg_scriptedKillCamNearBlur;
extern const dvar_t *cg_scriptedKillCamFarBlur;
extern const dvar_t *cg_scriptedKillCamNearBlurStart;
extern const dvar_t *cg_scriptedKillCamNearBlurEnd;
extern const dvar_t *cg_scriptedKillCamFarBlurDist;
extern const dvar_t *cg_destructibleKillCamFarBlurStart;
extern const dvar_t *cg_destructibleKillCamNearBlur;
extern const dvar_t *cg_destructibleKillCamFarBlur;
extern const dvar_t *cg_destructibleKillCamNearBlurStart;
extern const dvar_t *cg_destructibleKillCamNearBlurEnd;
extern const dvar_t *cg_destructibleKillCamFarBlurDist;

// name made up: 1400FCB20, part of the server's CG_UpdateTurretKillCam (00464430, cgame_mp/cg_killcam.cpp:423)
void CG_UpdateTurretKillCamDof(float distance, GfxDepthOfField *dof)
{
	const float farStart = Dvar_GetFloat(cg_turretKillCamFarBlurStart) + distance;
	dof->nearBlur = Dvar_GetFloat(cg_turretKillCamNearBlur);
	dof->farBlur = Dvar_GetFloat(cg_turretKillCamFarBlur);
	dof->nearStart = Dvar_GetFloat(cg_turretKillCamNearBlurStart);
	dof->nearEnd = Dvar_GetFloat(cg_turretKillCamNearBlurEnd);
	dof->farStart = farStart;
	dof->farEnd = farStart + Dvar_GetFloat(cg_turretKillCamFarBlurDist);
}

// 004602A0  cgame_mp/cg_killcam.cpp:585 (1400FD770): the only one whose near end is counted back from the target
void CG_UpdateHelicopterKillCamDof(float distance, GfxDepthOfField *dof)
{
	const float farStart = Dvar_GetFloat(cg_heliKillCamFarBlurStart) + distance;
	dof->nearBlur = Dvar_GetFloat(cg_heliKillCamNearBlur);
	dof->farBlur = Dvar_GetFloat(cg_heliKillCamFarBlur);
	dof->nearStart = Dvar_GetFloat(cg_heliKillCamNearBlurStart);
	dof->nearEnd = distance - Dvar_GetFloat(cg_heliKillCamNearBlurEnd);
	dof->farStart = farStart;
	dof->farEnd = farStart + Dvar_GetFloat(cg_heliKillCamFarBlurDist);
}

// 00460720  cgame_mp/cg_killcam.cpp:660 (1400FDBB0)
void CG_UpdateScriptedKillCamDof(float distance, GfxDepthOfField *dof)
{
	const float farStart = Dvar_GetFloat(cg_scriptedKillCamFarBlurStart) + distance;
	dof->nearBlur = Dvar_GetFloat(cg_scriptedKillCamNearBlur);
	dof->farBlur = Dvar_GetFloat(cg_scriptedKillCamFarBlur);
	dof->nearStart = Dvar_GetFloat(cg_scriptedKillCamNearBlurStart);
	dof->nearEnd = Dvar_GetFloat(cg_scriptedKillCamNearBlurEnd);
	dof->farStart = farStart;
	dof->farEnd = farStart + Dvar_GetFloat(cg_scriptedKillCamFarBlurDist);
}

// 00460AB0  cgame_mp/cg_killcam.cpp:756 (1400FE0A0)
void CG_UpdateDestructibleKillCamDof(float distance, GfxDepthOfField *dof)
{
	const float farStart = Dvar_GetFloat(cg_destructibleKillCamFarBlurStart) + distance;
	dof->nearBlur = Dvar_GetFloat(cg_destructibleKillCamNearBlur);
	dof->farBlur = Dvar_GetFloat(cg_destructibleKillCamFarBlur);
	dof->nearStart = Dvar_GetFloat(cg_destructibleKillCamNearBlurStart);
	dof->nearEnd = Dvar_GetFloat(cg_destructibleKillCamNearBlurEnd);
	dof->farStart = farStart;
	dof->farEnd = farStart + Dvar_GetFloat(cg_destructibleKillCamFarBlurDist);
}
#endif
