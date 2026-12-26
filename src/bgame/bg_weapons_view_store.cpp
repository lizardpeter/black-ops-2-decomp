// bgame/bg_weapons_view.cpp (CoDMPServer_PC: bg_weapons_view.obj)
//
// How the gun moves in the hands, for the client's picture and for the server's shots, Store builds.
#ifdef T6_STORE

#include "bgame/bg_weapons_view_store.h"

#include "universal/com_math.h"
#include "universal/dvar.h"
#include <math.h>
#include <xmmintrin.h>

extern const dvar_t *bg_useClientDamageKick;
extern const dvar_t *bg_serverDelayDamageKickForPing;
extern const dvar_t *bg_weaponBobAmplitudeSwimming;
extern const dvar_t *bg_weaponBobAmplitudeDtp;
extern const dvar_t *bg_weaponBobAmplitudeProne;
extern const dvar_t *bg_weaponBobAmplitudeDucked;
extern const dvar_t *bg_weaponBobAmplitudeSprinting;
extern const dvar_t *bg_weaponBobAmplitudeStanding;
extern const dvar_t *bg_weaponBobAmplitudeBaseLaser;
extern const dvar_t *bg_weaponBobAmplitudeRoll;
extern const dvar_t *bg_weaponBobAmplitudeRollLaser;
extern const dvar_t *bg_weaponBobMax;
extern const dvar_t *bg_weaponBobLag;

Weapon BG_GetViewmodelWeaponIndex(const playerState_s *ps);
bool BG_IsLaserSight(Weapon weapon);
enum weapOverlayReticle_t
{
	WEAPOVERLAYRETICLE_NONE = 0,
	WEAPOVERLAYRETICLE_CROSSHAIR = 1,
};
weapOverlayReticle_t BG_GetOverlayReticle(Weapon weapon);
void AnglesToAxis(const vec3_t &angles, vec3_t axis[3]);
extern "C" __m128 __libm_sse2_sincosf_(float angle);  // the C runtime's: the sine in lane 0, the cosine in lane 1

static const float PI = 3.14159265358979323846f;

// Dvar_GetVec2, inlined: it never looks at the dvar's type
static vec2_t GetVec2(const dvar_t *dvar)
{
	vec2_t v = {{0.0f, 0.0f}};
	if (dvar)
	{
		v.x = dvar->current.vector[0];
		v.y = dvar->current.vector[1];
	}
	return v;
}

// How far the gun may bob for the way the player moves: x sideways, y up. Name made up: the server has it twice, in
// each of the two functions below.
static float BobAmplitude(const playerState_s *ps, float speed, int axis)
{
	const WeaponDef *weapDef = BG_GetWeaponDef(ps->weapon);
	if (ps->waterlevel >= 4)
		return GetVec2(bg_weaponBobAmplitudeSwimming).v[axis];
	if (ps->pm_flags & 0x200000)  // diving to prone
		return GetVec2(bg_weaponBobAmplitudeDtp).v[axis] * speed * weapDef->vDtpBob.v[axis];
	if (ps->viewHeightTarget == 0xB)
		return GetVec2(bg_weaponBobAmplitudeProne).v[axis] * speed;
	if (ps->viewHeightTarget != 0x28 && (ps->pm_flags & PMF_SPRINTING))
		return GetVec2(bg_weaponBobAmplitudeSprinting).v[axis] * speed * weapDef->vSprintBob.v[axis];
	return (1.0f - ps->fWeaponPosFrac) * speed *
	       GetVec2(ps->viewHeightTarget == 0x28 ? bg_weaponBobAmplitudeDucked : bg_weaponBobAmplitudeStanding).v[axis];
}

// 0097BF50  bg_weapons_view.cpp:21 (14065DFB0)
float BG_CalculateWeaponMovement_VerticalBobFactor(const playerState_s *ps, float cycle, float speed)
{
	float amplitude = BobAmplitude(ps, speed, 1);
	const float most = Dvar_GetFloat(bg_weaponBobMax);
	if (most < amplitude)
		amplitude = most;
	return (sinf(cycle + cycle) * 0.75f + sinf(cycle * 4.0f + PI * 0.5f) * 0.15f) * amplitude;
}

// 0097C0C0  bg_weapons_view.cpp:85 (14065E1C0)
float BG_CalculateWeaponMovement_HorizontalBobFactor(const playerState_s *ps, float cycle, float speed)
{
	float amplitude = BobAmplitude(ps, speed, 0);
	const float most = Dvar_GetFloat(bg_weaponBobMax);
	if (most < amplitude)
		amplitude = most;
	return sinf(cycle) * amplitude;
}

// 0097C210  bg_weapons_view.cpp:150 (14065E380): the gun's slow wander while nothing else moves it. Crouching and
// lying down change it over time, half as fast as the clock.
void BG_ComputeAndApplyWeaponMovement_IdleAngles(weaponState_t *ws, vec3_t &angles)
{
	const playerState_s *ps = ws->ps;
	const Weapon weapon = BG_GetViewmodelWeaponIndex(ps);
	const WeaponDef *weapDef = BG_GetWeaponDef(weapon);
	float idle = BG_GetHipIdleAmount(weapon);
	if (weapDef->aimDownSight)
		idle = (BG_GetADSIdleAmount(weapon) - idle) * ps->fWeaponPosFrac + idle;
	float target;
	if (ps->eFlags & 8)
		target = weapDef->fIdleProneFactor;
	else if (ps->eFlags & 4)
		target = weapDef->fIdleCrouchFactor;
	else
		target = 1.0f;
	if (target != ws->fLastIdleFactor)
	{
		const float step = ws->frametime * 0.5f;
		if (target > ws->fLastIdleFactor)
		{
			ws->fLastIdleFactor += step;
			if (ws->fLastIdleFactor > target)
				ws->fLastIdleFactor = target;
		}
		else
		{
			ws->fLastIdleFactor -= step;
			if (ws->fLastIdleFactor < target)
				ws->fLastIdleFactor = target;
		}
	}
	idle *= ws->fLastIdleFactor;
	if (BG_GetOverlayReticle(weapon) != WEAPOVERLAYRETICLE_NONE)
		idle *= 1.0f - ps->fWeaponPosFrac;
	angles.z += sinf((float)ps->weaponIdleTime * 0.0005f) * idle * 0.01f;
	angles.y += sinf((float)ps->weaponIdleTime * 0.0007f) * idle * 0.01f;
	angles.x += sinf((float)ps->weaponIdleTime * 0.001f) * idle * 0.01f;
}

// 0097C3B0  bg_weapons_view.cpp:239 (14065E530): the jolt of being hit: in within a tenth of a second and out within
// four tenths, half that at the hip
void BG_ComputeAndApplyWeaponMovement_DamageKickAngles(weaponState_t *ws, vec3_t &angles)
{
	if (Dvar_GetBool(bg_useClientDamageKick) && ws->useDamageKickAngles)
	{
		angles.x += ws->damageKickAngles.x;
		angles.y += ws->damageKickAngles.y;
		angles.z += ws->damageKickAngles.z;
		return;
	}
	if (!ws->damageTime)
		return;
	const playerState_s *ps = ws->ps;
	const Weapon weapon = BG_GetViewmodelWeaponIndex(ps);
	const float adsFactor = (ps->fWeaponPosFrac + 1.0f) * 0.5f;
	const float timeIn = adsFactor * 100.0f;
	float factor = adsFactor;
	if (ps->fWeaponPosFrac != 0.0f && BG_GetOverlayReticle(weapon) != WEAPOVERLAYRETICLE_NONE)
		factor *= 1.0f - ps->fWeaponPosFrac * 0.75f;
	const float elapsed = (float)(ws->time - ws->damageTime);
	if (Dvar_GetBool(bg_serverDelayDamageKickForPing) && elapsed < 0.0f)
		return;
	float kick;
	bool over = false;
	if (elapsed < timeIn)
		kick = GetLeanFraction(elapsed / timeIn);
	else
	{
		// over adsFactor * 400: the original multiplies by 1 / 400 first
		const float out = (elapsed - timeIn) * (0.0025f / adsFactor);
		over = out >= 1.0f;
		kick = 1.0f - GetLeanFraction(out);
	}
	float pitch = 0.0f, yaw = 0.0f, roll = 0.0f;
	if (!over)
	{
		const float rolled = kick * factor * ws->v_dmg_roll;
		pitch = kick * factor * ws->v_dmg_pitch * 0.5f;
		yaw = -rolled;
		roll = rolled * 0.5f;
	}
	angles.x += pitch;
	angles.y += yaw;
	angles.z += roll;
	ws->damageKickAngles.x = pitch;
	ws->damageKickAngles.y = yaw;
	ws->damageKickAngles.z = roll;
}

// The step of BG_CalculateWeaponMovement_GunRecoil for one angle (14065F1F0): false while it still moves
bool BG_CalculateWeaponMovement_GunRecoil_SingleAngle(float *angle, float *speed, float frametime, float maxAngle,
                                                      float accel, float speedMax, float speedDecay, float staticDecay)
{
	if (__builtin_fabsf(*angle) < 0.25f && __builtin_fabsf(*speed) < 1.0f)
	{
		*angle = 0.0f;
		*speed = 0.0f;
		return true;
	}
	*angle += *speed * frametime;
	if (*angle > maxAngle)
	{
		*angle = maxAngle;
		if (*speed > 0.0f)
			*speed = 0.0f;
	}
	else if (*angle < -maxAngle)
	{
		*angle = -maxAngle;
		if (*speed < 0.0f)
			*speed = 0.0f;
	}
	if (*angle > 0.0f)
		*speed -= accel * frametime;
	else if (*angle < 0.0f)
		*speed += accel * frametime;

	*speed -= *speed * speedDecay * frametime;
	if (*speed > 0.0f)
	{
		*speed -= staticDecay * frametime;
		if (*speed < 0.0f)
			*speed = 0.0f;
	}
	else
	{
		*speed += staticDecay * frametime;
		if (*speed > 0.0f)
			*speed = 0.0f;
	}
	if (*speed > speedMax)
		*speed = speedMax;
	else if (*speed < -speedMax)
		*speed = -speedMax;
	return false;
}

// 0097D750  bg_weapons_view.cpp:1088 (14065F960): the gun's swing with the walk cycle
void BG_CalculateWeaponMovement_Bob(weaponState_t *ws)
{
	const playerState_s *ps = ws->ps;
	const Weapon weapon = BG_GetViewmodelWeaponIndex(ps);
	const WeaponDef *weapDef = BG_GetWeaponDef(weapon);
	float cycle = (float)(ps->bobCycle & 0xFF) * (PI / 255.0f);
	const bool laser = BG_IsLaserSight(weapon);
	cycle = Dvar_GetFloat(bg_weaponBobLag) * PI + (cycle + cycle) + PI * 4.0f;
	// without a laser the server reads bg_weaponBobAmplitudeBase
	const float speed = (laser ? Dvar_GetFloat(bg_weaponBobAmplitudeBaseLaser) : 0.16f) * ws->xyspeed;
	ws->bobAngles.x = BG_CalculateWeaponMovement_VerticalBobFactor(ps, cycle, speed) * -1.0f;
	ws->bobAngles.y = BG_CalculateWeaponMovement_HorizontalBobFactor(ps, cycle, speed) * -1.0f;
	const float rollScale = Dvar_GetFloat(laser ? bg_weaponBobAmplitudeRollLaser : bg_weaponBobAmplitudeRoll);
	const float roll = BG_CalculateWeaponMovement_HorizontalBobFactor(ps, cycle - 0.47123894f, rollScale * speed);
	ws->bobAngles.z = -roll < 0.0f ? 0.0f : roll;
	if (ps->fWeaponPosFrac > 0.0f)
	{
		const float scale = 1.0f - (1.0f - weapDef->fAdsBobFactor) * ps->fWeaponPosFrac;
		ws->bobAngles.x *= scale;
		ws->bobAngles.y *= scale;
		ws->bobAngles.z *= scale;
	}
}

// 0097D910  bg_weapons_view.cpp:1133 (14065FBC0): the gun's angles from its parts
void BG_SetWeaponMovementAngles(weaponState_t *ws, vec3_t *angles)
{
	const playerState_s *ps = ws->ps;
	angles->x = 0.0f;
	angles->y = 0.0f;
	angles->z = 0.0f;
	const float hip = 1.0f - (ps->fWeaponPosFrac + ps->fWeaponPosFrac);
	if (hip > 0.0f)
	{
		angles->x = hip * ws->baseAngles.x;
		angles->y = hip * ws->baseAngles.y;
		angles->z = hip * ws->baseAngles.z;
	}
	angles->x = AngleDelta(angles->x, ws->swayAngles.x);
	angles->y = AngleDelta(angles->y, ws->swayAngles.y);
	if (ps->leanf != 0.0f)
		angles->z -= (2.0f - __builtin_fabsf(ps->leanf)) * (ps->leanf + ps->leanf);  // GetLeanFraction twice
	angles->x += ws->recoilAngles.x;
	angles->y += ws->recoilAngles.y;
	angles->z += ws->recoilAngles.z;
	if (BG_GetOverlayReticle(BG_GetViewmodelWeaponIndex(ps)) != WEAPOVERLAYRETICLE_NONE)
	{
		const float bob = 1.0f - ps->fWeaponPosFrac;
		angles->x += bob * ws->bobAngles.x;
		angles->y += bob * ws->bobAngles.y;
		angles->z += bob * ws->bobAngles.z;
	}
	else
	{
		angles->x += ws->bobAngles.x;
		angles->y += ws->bobAngles.y;
		angles->z += ws->bobAngles.z;
	}
	BG_ComputeAndApplyWeaponMovement_IdleAngles(ws, *angles);
	BG_ComputeAndApplyWeaponMovement_DamageKickAngles(ws, *angles);
}

// (14065FE00; inlined in the server's BG_CalculateWeaponMovement): where the gun is, turned by its bob
void BG_SetWeaponMovementOrigin(weaponState_t *ws, vec3_t *origin)
{
	const playerState_s *ps = ws->ps;
	origin->x = 0.0f;
	origin->y = 0.0f;
	origin->z = 0.0f;
	const float hip = 1.0f - (ps->fWeaponPosFrac + ps->fWeaponPosFrac);
	if (hip > 0.0f)
	{
		origin->x = hip * ws->baseOrigin.x;
		origin->y = hip * ws->baseOrigin.y;
		origin->z = hip * ws->baseOrigin.z;
	}
	origin->y -= ws->swayOrigin.y;
	origin->z += ws->swayOrigin.z;
	if (ps->leanf != 0.0f && ps->fWeaponPosFrac < 1.0f)
	{
		const float lean = GetLeanFraction(ps->leanf);
		const float aside = (1.0f - ps->fWeaponPosFrac) * lean * 1.6f;
		alignas(16) float sincos[4];
		_mm_store_ps(sincos, __libm_sse2_sincosf_(lean * -0.034906585f));  // two degrees at a full lean
		origin->y += -sincos[1] * aside;
		origin->z += -sincos[0] * aside;
	}
	vec3_t axis[3];
	AnglesToAxis(ws->bobAngles, axis);
	const vec3_t v = *origin;  // MatrixTransformVector, inlined
	origin->x = v.x * axis[0].x + v.y * axis[1].x + v.z * axis[2].x;
	origin->y = v.x * axis[0].y + v.y * axis[1].y + v.z * axis[2].y;
	origin->z = v.x * axis[0].z + v.y * axis[1].z + v.z * axis[2].z;
}

// 0097BF50's file, bg_weapons_view.cpp: inlined. Springs the gun back from its kick, in steps of 5 ms and what is left
// of the frame, so the path depends a little on the frame rate (B0199).
static void BG_CalculateWeaponMovement_GunRecoil(weaponState_t *ws)
{
	const playerState_s *ps = ws->ps;
	const WeaponDef *weapDef = BG_GetWeaponDef(BG_GetViewmodelWeaponIndex(ps));
	if (!weapDef->aimDownSight)
		return;
	const float ads = ps->fWeaponPosFrac;
	const float accel = (weapDef->fAdsGunKickAccel - weapDef->fHipGunKickAccel) * ads + weapDef->fHipGunKickAccel;
	const float speedMax = (weapDef->fAdsGunKickSpeedMax - weapDef->fHipGunKickSpeedMax) * ads + weapDef->fHipGunKickSpeedMax;
	const float speedDecay = (weapDef->fAdsGunKickSpeedDecay - weapDef->fHipGunKickSpeedDecay) * ads + weapDef->fHipGunKickSpeedDecay;
	const float staticDecay = (weapDef->fAdsGunKickStaticDecay - weapDef->fHipGunKickStaticDecay) * ads + weapDef->fHipGunKickStaticDecay;
	for (float left = ws->frametime; left > 0.0f;)
	{
		float step = left;
		left = 0.0f;
		if (step > 0.005f)
		{
			left = step - 0.005f;
			step = 0.005f;
		}
		const bool pitchStill = BG_CalculateWeaponMovement_GunRecoil_SingleAngle(
			&ws->recoilAngles.x, &ws->recoilSpeed.x, step, weapDef->fGunMaxPitch, accel, speedMax, speedDecay, staticDecay);
		const bool yawStill = BG_CalculateWeaponMovement_GunRecoil_SingleAngle(
			&ws->recoilAngles.y, &ws->recoilSpeed.y, step, weapDef->fGunMaxYaw, accel, speedMax, speedDecay, staticDecay);
		if (pitchStill && yawStill)
			break;
	}
}

// 0097DBA0  bg_weapons_view.cpp:1159
// Store: MP 140660010, ZM 14065D700
void BG_CalculateWeaponMovement(weaponState_t *ws, vec3_t *origin, vec3_t *angles)
{
	BG_CalculateWeaponMovement_Base(ws);
	BG_CalculateWeaponMovement_Sway(ws);
	BG_CalculateWeaponMovement_GunRecoil(ws);
	BG_CalculateWeaponMovement_Bob(ws);
	if (angles)
		BG_SetWeaponMovementAngles(ws, angles);
	if (origin)
		BG_SetWeaponMovementOrigin(ws, origin);
}

#ifndef T6_STORE_SP
extern const dvar_t *bg_viewBobAmplitudeSwimming;
extern const dvar_t *bg_viewBobAmplitudeDtp;
extern const dvar_t *bg_viewBobAmplitudeProne;
extern const dvar_t *bg_viewBobAmplitudeDucked;
extern const dvar_t *bg_viewBobAmplitudeDuckedAds;
extern const dvar_t *bg_viewBobAmplitudeSprinting;
extern const dvar_t *bg_viewBobAmplitudeStanding;
extern const dvar_t *bg_viewBobAmplitudeStandingAds;
extern const dvar_t *bg_bobMax;

static float ViewBobAmplitude(const playerState_s *ps, float speed, int axis)
{
	if (ps->waterlevel >= 4)
		return GetVec2(bg_viewBobAmplitudeSwimming).v[axis];
	if (ps->pm_flags & 0x200000)
		return GetVec2(bg_viewBobAmplitudeDtp).v[axis] * speed;
	if (ps->viewHeightTarget == 11)
		return GetVec2(bg_viewBobAmplitudeProne).v[axis] * speed;
	const bool ducked = ps->viewHeightTarget == 40;
	if (!ducked && (ps->pm_flags & 0x8000))
		return GetVec2(bg_viewBobAmplitudeSprinting).v[axis] * speed;
	const float hip = GetVec2(ducked ? bg_viewBobAmplitudeDucked : bg_viewBobAmplitudeStanding).v[axis];
	const float ads = GetVec2(ducked ? bg_viewBobAmplitudeDuckedAds : bg_viewBobAmplitudeStandingAds).v[axis];
	return ((1.0f - ps->fWeaponPosFrac) * hip + ads * ps->fWeaponPosFrac) * speed;
}

// 0097E0D0  bg_weapons_view.cpp:1178 (1406602A0)
float BG_CalculateViewMovement_VerticalBobFactor(const playerState_s *ps, float cycle, float speed)
{
	const float amplitude = ViewBobAmplitude(ps, speed, 1);
	const float limit = Dvar_GetFloat(bg_bobMax);
	const float wave = sinf(cycle + cycle) * 0.75f + sinf(cycle * 4.0f + PI * 0.5f) * 0.15f;
	return wave * (amplitude <= limit ? amplitude : limit);
}

// 0097E240  bg_weapons_view.cpp:1228 (140660470)
float BG_CalculateViewMovement_HorizontalBobFactor(const playerState_s *ps, float cycle, float speed)
{
	const float amplitude = ViewBobAmplitude(ps, speed, 0);
	const float limit = Dvar_GetFloat(bg_bobMax);
	return sinf(cycle) * (amplitude <= limit ? amplitude : limit);
}
#endif
#endif
