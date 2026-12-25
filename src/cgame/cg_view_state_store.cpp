// cgame/cg_main.cpp, cg_camera.cpp, cg_draw_debug.cpp, cg_sound.cpp and cgame_mp/cg_killcam.cpp, Store build: small
// questions about a local client's view. Each comment gives the server's address, file and line and the Store MP's address.
#ifdef T6_STORE
#include "cgame/cg_script_store.h"
#include "sound/snd_public_async_store.h"
#include "universal/dvar.h"

extern const dvar_t *r_fontResolution;
extern const dvar_t *cg_fov_default;
extern const dvar_t *cg_fov_default_thirdperson;
extern const dvar_t *cg_turretKillCamHeightIncrease;
extern const dvar_t *cg_microwaveTurretKillCamHeightIncrease;

// 0041DBE0  cgame/cg_camera.cpp:259 (1400BF890): from where the view is now, unless one that ends later is on its way. The
// comparison is the original's: what is left of the old one counts in seconds of its duration, minus milliseconds.
void CG_StartCameraTween(LocalClientNum_t, float tweenTime)
{
	cg_t *cgameGlob = cgArray;
	Camera &camera = cgameGlob->cameraData;
	if ((camera.tweenDuration - static_cast<float>(cgameGlob->time - camera.tweenStartTime)) * 0.001f > tweenTime)
		return;
	camera.tweenDuration = tweenTime;
	camera.tweenStartTime = cgameGlob->time;
	camera.tweenStartFOV = camera.lastFOV >= 4.0f ? camera.lastFOV : 4.0f;
	camera.tweenStartOrg = camera.lastViewOrg;
	camera.tweenStartAngles = camera.lastViewAngles;
}

// 004304D0  cgame/cg_draw_debug.cpp:3401 (1400D0050)
float CG_GetCornerDebugPrintScale_X()
{
	if (!r_fontResolution)
		return 0.7f;
	return 504.0f / static_cast<float>(Dvar_GetInt(r_fontResolution));  // 0.7 at 720 lines
}

// 0045D380  cgame/cg_main.cpp:351 (1400F9280)
float CG_GetDefaultFovForView(LocalClientNum_t)
{
	const bool thirdPerson = cgArray->predictedPlayerState.bThirdPerson || cgArray->bThirdPerson;
	return Dvar_GetFloat(thirdPerson ? cg_fov_default_thirdperson : cg_fov_default);
}

// 0045FF30  cgame_mp/cg_killcam.cpp:353 (1400FCCF0)
float CG_GetTurretKillcamHeightIncrease(LocalClientNum_t localClientNum)
{
	const int entityNum = cgArray->killCamEntity;
	if (entityNum != ENTITYNUM_NONE)
	{
		const centity_t *cent = CG_GetEntity(localClientNum, entityNum);
		if ((cent->packed_bits[0] & NEXT_VALID) && (cent->nextState.lerp.u.turret.flags & 0x80))
			return Dvar_GetFloat(cg_microwaveTurretKillCamHeightIncrease);
	}
	return Dvar_GetFloat(cg_turretKillCamHeightIncrease);
}

// 004B5CC0  cgame/cg_sound.cpp:253 (14015E5E0): the entity's number in the low 12 bits; 5 bits that tell one use of the
// number from the next; the local client; whether it is one of the world's; whether he watches another; the player's team
SndEntHandle CG_SndEntHandle(LocalClientNum_t localClientNum, int entIndex)
{
	const cg_t *cgameGlob = cgArray;
	const unsigned int spectating = cgameGlob->inKillCam || (cgameGlob->predictedPlayerState.otherFlags & 2);
	const centity_t *cent = CG_GetEntity(localClientNum, entIndex);
	unsigned int team = 0;
	if (cent->nextState.eType == ET_PLAYER)
		team = static_cast<unsigned int>(cgameGlob->bgs.clientinfo[cent->nextState.number].team);
	const unsigned int world = entIndex == ENTITYNUM_WORLD || cent->nextState.eType > ET_ZBARRIER ? 4 : 0;
	SndEntHandle ent;
	ent.handle = (team & 0xF) << 21 | spectating << 20 | (localClientNum & 3) << 17 | world << 17 |
	             (cent->nextState.lerp.useCount & 0x1F) << 12 | (static_cast<unsigned int>(entIndex) & 0xFFF);
	return ent;
}

// 14018E600, name made up: whether what the view is locked to is a weapon of guidedMissileType 2, not
// CG_RenderPlayerFromMissilePOV as the matcher has it
bool CG_ViewLockedToGuidedMissile(LocalClientNum_t localClientNum)
{
	const playerState_s *ps = &cgArray->predictedPlayerState;
	if (!(ps->eFlags2 & 0x10000000) || ps->viewlocked_entNum == ENTITYNUM_NONE)
		return false;
	const centity_t *cent = CG_GetEntity(localClientNum, ps->viewlocked_entNum);
	if (!(cent->packed_bits[0] & 2) || !cent->nextState.weapon.weaponData || !cent->nextState.weapon.weaponIdx)
		return false;
	return bg_weaponVariantDefs[cent->nextState.weapon.weaponIdx]->weapDef->guidedMissileType == 2;
}
#endif
