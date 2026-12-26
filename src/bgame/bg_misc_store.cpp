// bgame/bg_misc.cpp (CoDMPServer_PC: bg_misc.obj), Store builds.
#ifdef T6_STORE

#include "bgame/bg_misc_store.h"
#include "bgame/bg_vehicle_store.h"
#include "bgame/bg_weapons_view_store.h"
#include "universal/com_math.h"
#include "bgame/bg_weapons_store.h"
#include "game_mp/g_local_mp.h"
#include "qcommon/qcommon.h"
#include <math.h>
#include <string.h>
#include <xmmintrin.h>
#include "universal/dvar.h"

const char *Com_LoadRawTextFile(const char *fullpath);
int Com_LoadDvarsFromBufferOptional(const char **dvarnames, bool *isOptional, unsigned int numDvars, const char *buffer,
                                    const char *filename);

#ifndef T6_STORE_SP  // Campaign's switch at 140099F40 lacks moon gravity.
extern const dvar_t *throwback_enabled;
extern const dvar_t *bg_gravity;
extern const dvar_t *bg_lowGravity;
extern const dvar_t *bg_moonGravity;

namespace
{
enum trType_t
{
	TR_STATIONARY = 0,
	TR_INTERPOLATE = 1,
	TR_LINEAR = 3,
	TR_LINEAR_STOP = 4,
	TR_SINE = 5,
	TR_GRAVITY = 6,
	TR_LOW_GRAVITY = 7,
	TR_ACCELERATE = 8,
	TR_DECELERATE = 9,
	TR_PHYSICS = 10,
	TR_XDOLL = 11,
	TR_RAGDOLL = 12,
	TR_RAGDOLL_GRAVITY = 13,
	TR_RAGDOLL_INTERPOLATE = 14,
	TR_MOON_GRAVITY = 15,
};

const dvar_t *TrajectoryGravity(unsigned char type)
{
	if (type == TR_LOW_GRAVITY)
		return bg_lowGravity;
	if (type == TR_MOON_GRAVITY)
		return bg_moonGravity;
	return bg_gravity;
}

float TrajectoryPhase(const trajectory_t *tr, int atTime)
{
	const float halfPhase = ((float)(atTime - tr->trTime) / (float)tr->trDuration) * 3.1415927f;
	return halfPhase + halfPhase;
}

void TrajectoryOffset(const trajectory_t *tr, float scale, vec3_t &result)
{
	for (int i = 0; i < 3; ++i)
		result[i] = scale * tr->trDelta[i] + tr->trBase[i];
}
}

// 0093C710  bg_misc.cpp:1718 (14061F900), the internal switch. Callers handle stationary and interpolated
// positions before reaching this function.
void BG_EvaluateTrajectory(const trajectory_t *tr, int atTime, vec3_t &result)
{
	switch (tr->trType)
	{
	case TR_LINEAR:
	case TR_XDOLL:
	case TR_RAGDOLL:
		TrajectoryOffset(tr, (float)(atTime - tr->trTime) * 0.001f, result);
		return;
	case TR_LINEAR_STOP:
		if (atTime > tr->trTime + tr->trDuration)
			atTime = tr->trTime + tr->trDuration;
		TrajectoryOffset(tr, atTime > tr->trTime ? (float)(atTime - tr->trTime) * 0.001f : 0.0f, result);
		return;
	case TR_SINE:
		if (!tr->trDuration)
			result = tr->trBase;
		else
			TrajectoryOffset(tr, sinf(TrajectoryPhase(tr, atTime)), result);
		return;
	case TR_GRAVITY:
	case TR_RAGDOLL_GRAVITY:
	case TR_LOW_GRAVITY:
	case TR_MOON_GRAVITY:
	{
		const float t = (float)(atTime - tr->trTime) * 0.001f;
		TrajectoryOffset(tr, t, result);
		result.z -= (t * t) * (Dvar_GetFloat(TrajectoryGravity(tr->trType)) * 0.5f);
		return;
	}
	case TR_ACCELERATE:
	case TR_DECELERATE:
	{
		if (!tr->trDuration)
		{
			result = tr->trBase;
			return;
		}
		if (atTime > tr->trTime + tr->trDuration)
			atTime = tr->trTime + tr->trDuration;
		const float t = (float)(atTime - tr->trTime) * 0.001f;
		const vec3_t &v = tr->trDelta;
		const float length = __builtin_sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
		const float inverse = 1.0f / (length > 0.0f ? length : 1.0f);
		for (int i = 0; i < 3; ++i)
			result[i] = v[i] * inverse;
		const bool decel = tr->trType == TR_DECELERATE;
		const float halfAccel = ((decel ? -0.5f : 0.5f) / 0.001f) / (float)tr->trDuration * length;
		for (int i = 0; i < 3; ++i)
		{
			const float base = decel ? t * v[i] + tr->trBase[i] : tr->trBase[i];
			result[i] = base + halfAccel * (t * t) * result[i];
		}
		return;
	}
	default:
		Com_Error(ERR_DROP, "\x15" "BG_EvaluateTrajectory: unknown trType: %i", tr->trType);
	}
}

// 0093EF10  bg_misc.cpp:1540 (14061F520)
int BG_PlayerTouchesItem(const playerState_s *ps, const entityState_s *item, int atTime)
{
	const trajectory_t &tr = item->lerp.pos;
	vec3_t origin;
	if (tr.trType == TR_STATIONARY || tr.trType == TR_INTERPOLATE || tr.trType == TR_PHYSICS ||
	    tr.trType == TR_RAGDOLL_INTERPOLATE)
		origin = tr.trBase;
	else
		BG_EvaluateTrajectory(&tr, atTime, origin);

	const float dx = ps->origin.x - origin.x;
	const float dy = ps->origin.y - origin.y;
	const float dz = ps->origin.z - origin.z;
	return dx <= 36.0f && dx >= -36.0f && dy <= 36.0f && dy >= -36.0f && dz <= 18.0f && dz >= -88.0f;
}

// 0093C300  bg_misc.cpp:1558, inlined in WeaponEntCanBeGrabbed.
static bool HaveRoomForAmmo(const playerState_s *ps, Weapon weapon)
{
	const Weapon pool = BG_GetWeaponForAmmoPool(weapon);
	if (!*BG_GetWeaponVariantDef(weapon)->szAmmoName)
		return true;
	for (const PlayerHeldWeapon &held : ps->heldWeapons)
	{
		const Weapon w = held.weapon;
		if (!w.weaponData || !w.weaponIdx)
			continue;
		if (BG_GetWeaponForAmmoPool(w).weaponData == pool.weaponData && BG_GetMaxPickupableAmmo(ps, w) > 0)
			return true;
		if (BG_GetWeaponForAmmoPool(w).weaponIdx == pool.weaponIdx && BG_GetMaxPickupableAmmo(ps, w) > 0)
			return true;
	}
	return false;
}

// 00967740  bg_weapons.cpp:8179, likewise inlined.
static bool BG_PlayerHasCompatibleWeapon(const playerState_s *ps, Weapon weapon)
{
	const Weapon pool = BG_GetWeaponForAmmoPool(weapon);
	for (const PlayerHeldWeapon &held : ps->heldWeapons)
	{
		const Weapon w = held.weapon;
		if (w.weaponData && w.weaponIdx)
		{
			const Weapon other = BG_GetWeaponForAmmoPool(w);
			if (other.weaponData == pool.weaponData || other.weaponIdx == pool.weaponIdx)
				return true;
		}
	}
	return false;
}

// 0093C470  bg_misc.cpp:1622 (14061F5E0), including BG_PlayerCanPickUpWeaponType 0093C3D0.
bool WeaponEntCanBeGrabbed(const entityState_s *ent, const playerState_s *ps, int touched, Weapon weapon)
{
	const WeaponDef *def = BG_GetWeaponDef(weapon);
	if ((ps->pm_type == 7 || ps->pm_type == 8) && def->weapClass != WEAPCLASS_GRENADE)
		return false;
	if (def->offhandClass == OFFHAND_CLASS_FLASH_GRENADE && ps->offhandSecondary != PLAYER_OFFHAND_SECONDARY_FLASH)
		return false;
	if (def->offhandClass == OFFHAND_CLASS_SMOKE_GRENADE && ps->offhandSecondary != PLAYER_OFFHAND_SECONDARY_SMOKE)
		return false;
	if (ent->eType == ET_MISSILE && def->bThrowBack && Dvar_GetBool(throwback_enabled))
		return true;
	if (!touched)
		return !BG_GetHeldWeaponConst(ps, weapon);

	const bool room = HaveRoomForAmmo(ps, weapon);
	if (def->offhandClass == OFFHAND_CLASS_FRAG_GRENADE && room)
		return true;
	if ((BG_GetHeldWeaponConst(ps, weapon) || BG_PlayerHasCompatibleWeapon(ps, weapon)) && room)
		return true;
	if (!(ent->lerp.eFlags2 & 0x800000))
		return false;
	return (ps->perks[PERK_SCAVENGER >> 5] & (1u << (PERK_SCAVENGER & 31))) ||
	       BG_WeaponHasPerk(BG_GetViewmodelWeaponIndex(ps), PERK_SCAVENGER);
}

// 0093C560  bg_misc.cpp:1659 (14061F870)
int BG_CanItemBeGrabbed(const entityState_s *ent, const playerState_s *ps, int touched)
{
	if ((ps->weapFlags & 0x80) || ent->clientNum == ps->clientNum)
		return 0;
	if (WeaponEntCanBeGrabbed(ent, ps, touched, ent->weapon))
		return 1;
	const Weapon alt = BG_GetAltWeapon(ent->weapon);
	return alt.weaponData && alt.weaponIdx && WeaponEntCanBeGrabbed(ent, ps, touched, alt);
}

// 0093CD80  bg_misc.cpp:1842 (14061FE80)
void BG_EvaluateTrajectoryDelta(const trajectory_t *tr, int atTime, vec3_t &result)
{
	float scale;
	switch (tr->trType)
	{
	case TR_STATIONARY:
	case TR_INTERPOLATE:
		result = {};
		return;
	case TR_LINEAR:
		result = tr->trDelta;
		return;
	case TR_LINEAR_STOP:
		result = atTime > tr->trTime + tr->trDuration ? vec3_t{} : tr->trDelta;
		return;
	case TR_SINE:
		// B0522: unlike position, the delta divides by trDuration even when it is zero.
		scale = cosf(TrajectoryPhase(tr, atTime)) * 0.5f;
		break;
	case TR_GRAVITY:
	case TR_LOW_GRAVITY:
	case TR_MOON_GRAVITY:
		result = tr->trDelta;
		result.z -= (float)(atTime - tr->trTime) * Dvar_GetFloat(TrajectoryGravity(tr->trType)) * 0.001f;
		return;
	case TR_ACCELERATE:
	case TR_DECELERATE:
	{
		if (atTime > tr->trTime + tr->trDuration)
		{
			result = {};
			return;
		}
		// B0523: scales by elapsed seconds squared or elapsed seconds, independent of duration.
		const float ms = (float)(atTime - tr->trTime);
		scale = tr->trType == TR_ACCELERATE ? ms * ms * (0.001f * 0.001f) : ms * 0.001f;
		break;
	}
	default:
		Com_Error(ERR_DROP, "\x15" "BG_EvaluateTrajectoryDelta: unknown trType: %i", tr->trType);
		return;
	}
	for (int i = 0; i < 3; ++i)
		result[i] = scale * tr->trDelta[i];
}

// 0093D240  bg_misc.cpp:2001 (140620160), with the 16-bit XY and 17-bit Z limits inlined.
// Convert the position and both endpoints separately, preserving CVTTSS2SI's result outside the int range.
bool BG_ValidateOrigin(const vec3_t &pos, const vec3_t &mapCenter)
{
	auto truncate = [](float value) { return _mm_cvttss_si32(_mm_set_ss(value)); };
	auto fits = [&](int i, float limit)
	{
		int value = truncate(pos[i]);
		return value <= truncate(mapCenter[i] + limit) && value >= truncate(mapCenter[i] - limit);
	};
	return fits(2, 65536.0f) && fits(0, 32768.0f) && fits(1, 32768.0f);
}

#endif

// 010B4E90's table: what a .shock file may set
static const char *const bgShockDvarNames[32] = {
	"bg_shock_screenType", "bg_shock_screenBlurBlendTime", "bg_shock_screenBlurBlendFadeTime",
	"bg_shock_screenFlashWhiteFadeTime", "bg_shock_screenFlashShotFadeTime", "bg_shock_viewKickPeriod",
	"bg_shock_viewKickRadius", "bg_shock_viewKickFadeTime", "bg_shock_soundLoop", "bg_shock_soundLoopSilent",
	"bg_shock_soundEnd", "bg_shock_soundEndAbort", "bg_shock_sound", "bg_shock_soundFadeInTime",
	"bg_shock_soundFadeOutTime", "bg_shock_soundLoopFadeTime", "bg_shock_soundLoopEndDelay", "bg_shock_soundRoomType",
	"bg_shock_soundDryLevel", "bg_shock_soundWetLevel", "bg_shock_soundModEndDelay", "bg_shock_soundSnapshot",
	"bg_shock_lookControl", "bg_shock_lookControl_maxpitchspeed", "bg_shock_lookControl_maxyawspeed",
	"bg_shock_lookControl_mousesensitivityscale", "bg_shock_lookControl_fadeTime", "bg_shock_movement",
	"bg_shock_animation", "bg_shock_visionset_name", "bg_shock_visionset_inTime", "bg_shock_visionset_outTime",
};

// 0093D8A0  bg_misc.cpp:2909 (140621E40): a HUD element's colour while it fades
void BG_LerpHudColors(const hudelem_s *elem, int time, hudelem_color_t *toColor)
{
	const int fadeTime = elem->fadeTime;
	int elapsed = time - elem->fadeStartTime;
	if (fadeTime <= 0 || elapsed >= fadeTime)
	{
		*toColor = elem->color;
		return;
	}
	if (elapsed < 0)
		elapsed = 0;
	const float lerp = (float)elapsed / (float)fadeTime;
	toColor->r = (unsigned char)(int)((float)(elem->color.r - elem->fromColor.r) * lerp + (float)elem->fromColor.r);
	toColor->g = (unsigned char)(int)((float)(elem->color.g - elem->fromColor.g) * lerp + (float)elem->fromColor.g);
	toColor->b = (unsigned char)(int)((float)(elem->color.b - elem->fromColor.b) * lerp + (float)elem->fromColor.b);
	toColor->a = (unsigned char)(int)((float)(elem->color.a - elem->fromColor.a) * lerp + (float)elem->fromColor.a);
}

// 0093D9E0  bg_misc.cpp:2935 (140621F30): reads a shellshock's settings, or the default ones. The server says so when
// a file is missing.
int BG_LoadShellShockDvars(const char *name)
{
	char fullpath[64];
	Com_sprintf(fullpath, sizeof(fullpath), "shock/%s.shock", name);
	const char *buffer = Com_LoadRawTextFile(fullpath);
	if (!buffer)
	{
		buffer = Com_LoadRawTextFile("shock/default.shock");
		if (!buffer)
			return 0;
	}
	const char *bg_shock_dvar_names[32];  // the server's is static
	for (int i = 0; i < 32; ++i)
		bg_shock_dvar_names[i] = bgShockDvarNames[i];
	return Com_LoadDvarsFromBufferOptional(bg_shock_dvar_names, nullptr, 32, buffer, fullpath);
}

#ifndef T6_STORE_SP
extern const dvar_t *bg_shock_screenBlurBlendTime;
extern const dvar_t *bg_shock_screenBlurBlendFadeTime;
extern const dvar_t *bg_shock_screenFlashShotFadeTime;
extern const dvar_t *bg_shock_screenFlashWhiteFadeTime;
extern const dvar_t *bg_shock_screenType;
extern const dvar_t *bg_shock_viewKickPeriod;
extern const dvar_t *bg_shock_viewKickRadius;
extern const dvar_t *bg_shock_sound;
extern const dvar_t *bg_shock_soundLoop;
extern const dvar_t *bg_shock_soundLoopSilent;
extern const dvar_t *bg_shock_soundEnd;
extern const dvar_t *bg_shock_soundEndAbort;
extern const dvar_t *bg_shock_soundFadeInTime;
extern const dvar_t *bg_shock_soundFadeOutTime;
extern const dvar_t *bg_shock_soundLoopFadeTime;
extern const dvar_t *bg_shock_soundLoopEndDelay;
extern const dvar_t *bg_shock_soundRoomType;
extern const dvar_t *bg_shock_soundDryLevel;
extern const dvar_t *bg_shock_soundWetLevel;
extern const dvar_t *bg_shock_soundModEndDelay;
extern const dvar_t *bg_shock_lookControl;
extern const dvar_t *bg_shock_lookControl_fadeTime;
extern const dvar_t *bg_shock_lookControl_maxpitchspeed;
extern const dvar_t *bg_shock_lookControl_maxyawspeed;
extern const dvar_t *bg_shock_lookControl_mousesensitivityscale;
extern const dvar_t *bg_shock_movement;
extern const dvar_t *bg_shock_animation;
extern const dvar_t *bg_shock_visionset_name;
extern const dvar_t *bg_shock_visionset_inTime;
extern const dvar_t *bg_shock_visionset_outTime;
extern const dvar_t *perk_sprintMultiplier;

// Dvar_GetString, inlined.
static const char *ShockString(const dvar_t *dvar)
{
	if (!dvar)
		return "";
	if (dvar->type == DVAR_TYPE_ENUM)
		return dvar->domain.enumeration.stringCount ? dvar->domain.enumeration.strings[dvar->current.integer] : "";
	return dvar->current.string;
}

static int ShockMilliseconds(const dvar_t *dvar)
{
	const float value = Dvar_GetFloat(dvar) * 1000.0f + 0.5f;
	const int whole = _mm_cvttss_si32(_mm_set_ss(value));
	if (whole != (int)0x80000000 && (float)whole > value)
		return whole - 1;
	return whole;
}

// 0093DAB0  bg_misc.cpp:2969 (140621FE0)
void BG_SetShellShockParmsFromDvars(shellshock_parms_t *parms)
{
	auto &screen = parms->screenBlend;
	screen.blurredEffectTime = ShockMilliseconds(bg_shock_screenBlurBlendTime);
	screen.blurredFadeTime = ShockMilliseconds(bg_shock_screenBlurBlendFadeTime);
	screen.flashShotFadeTime = ShockMilliseconds(bg_shock_screenFlashShotFadeTime);
	screen.flashWhiteFadeTime = ShockMilliseconds(bg_shock_screenFlashWhiteFadeTime);
	screen.type = (ShockViewTypes)Dvar_GetInt(bg_shock_screenType);

	// B0535: the .shock file accepts viewKickFadeTime and soundSnapshot, but the former is
	// fixed at three seconds here and the latter's 64-byte destination is left alone.
	parms->view.fadeTime = 3000;
	const float period = Dvar_GetFloat(bg_shock_viewKickPeriod);
	parms->view.kickRate = 0.001f / (period > 0.001f ? period : 0.001f);
	parms->view.kickRadius = Dvar_GetFloat(bg_shock_viewKickRadius);

	auto &sound = parms->sound;
	sound.affect = Dvar_GetBool(bg_shock_sound);
	// B0536: strncpy fills every byte and leaves no terminator for names of 64 bytes or more.
	strncpy(sound.loop, ShockString(bg_shock_soundLoop), sizeof(sound.loop));
	strncpy(sound.loopSilent, ShockString(bg_shock_soundLoopSilent), sizeof(sound.loopSilent));
	strncpy(sound.end, ShockString(bg_shock_soundEnd), sizeof(sound.end));
	strncpy(sound.endAbort, ShockString(bg_shock_soundEndAbort), sizeof(sound.endAbort));
	sound.fadeInTime = ShockMilliseconds(bg_shock_soundFadeInTime);
	sound.fadeOutTime = ShockMilliseconds(bg_shock_soundFadeOutTime);
	sound.loopFadeTime = ShockMilliseconds(bg_shock_soundLoopFadeTime);
	sound.loopEndDelay = ShockMilliseconds(bg_shock_soundLoopEndDelay);
	strncpy(sound.roomtype, ShockString(bg_shock_soundRoomType), sizeof(sound.roomtype));
	sound.drylevel = Dvar_GetFloat(bg_shock_soundDryLevel);
	sound.wetlevel = Dvar_GetFloat(bg_shock_soundWetLevel);
	sound.modEndDelay = ShockMilliseconds(bg_shock_soundModEndDelay);

	auto &look = parms->lookControl;
	look.affect = Dvar_GetBool(bg_shock_lookControl);
	look.fadeTime = ShockMilliseconds(bg_shock_lookControl_fadeTime);
	look.maxPitchSpeed = Dvar_GetFloat(bg_shock_lookControl_maxpitchspeed);
	look.maxYawSpeed = Dvar_GetFloat(bg_shock_lookControl_maxyawspeed);
	look.mouseSensitivity = Dvar_GetFloat(bg_shock_lookControl_mousesensitivityscale);
	parms->movement.scale = Dvar_GetFloat(bg_shock_movement);
	parms->animation.affect = Dvar_GetBool(bg_shock_animation);

	auto &vision = parms->visionSet;
	I_strncpyz(vision.name, ShockString(bg_shock_visionset_name), sizeof(vision.name));
	vision.inTime = _mm_cvttss_si32(_mm_set_ss(Dvar_GetFloat(bg_shock_visionset_inTime) * 1000.0f));
	vision.outTime = _mm_cvttss_si32(_mm_set_ss(Dvar_GetFloat(bg_shock_visionset_outTime) * 1000.0f));
}

// 0093E260  bg_misc.cpp:3104 (140622AA0). Store uses a fixed 740 ms for a vehicle.
int BG_GetMaxSprintTime(const playerState_s *ps)
{
	float duration = (ps->eFlags & EF_VEHICLE_DRIVER) ? 740.0f :
	                 (float)ps->sprintDuration * BG_GetWeaponDef(ps->weapon)->sprintDurationScale;
	constexpr int PERK_LONGERSPRINT = 0x25;
	if ((ps->perks[1] & (1u << (PERK_LONGERSPRINT - 32))) || BG_WeaponHasPerk(BG_GetViewmodelWeaponIndex(ps), PERK_LONGERSPRINT))
		duration *= Dvar_GetFloat(perk_sprintMultiplier);
	const int msec = _mm_cvttss_si32(_mm_set_ss(duration));
	return msec < 0x4000 ? msec : 0x3FFF;
}

// CoDMP_X360 829962B8, inlined in the server's BG_ShieldHitEncode 0093E5F0 (Store 140622EC0).
int EncodeShieldPosToSegment(float pos, float minPos, float maxPos, int segments)
{
	const float width = (maxPos - minPos) / (float)segments;
	float clipped = maxPos - width * 0.5f;
	if (!(pos - clipped >= 0.0f))
		clipped = pos;
	if (minPos - pos >= 0.0f)
		clipped = minPos;
	return _mm_cvttss_si32(_mm_set_ss((clipped - minPos) / width));
}

extern int num_heli_height_lock_patches;
bool CM_GetHeliHeight(const vec3_t &pt, float checkdist, float *result, bool checkDisabledPatches);
void AnglesToAxis(const vec3_t &angles, vec3_t *const axis);
void AxisToAngles(const vec3_t *const axis, vec3_t &angles);
extern "C" __m128 Store_SinCosPair(float yaw, float pitch);

// 0093E3D0  bg_misc.cpp:3180 (140622B70). The local turn has zero roll, so its matrix
// only needs one pair of sine/cosine evaluations.
void BG_UpdateClientControlledMissile(vec3_t &angles, const usercmd_s *cmd, int msec)
{
	const float seconds = (float)msec * 0.001f;
	const float pitch = (float)cmd->pitchmove * seconds * (cmd->lastInput ? -0.27559054f : -0.11811024f);
	const float yaw = seconds * (cmd->lastInput ? 0.61086524f : 0.34906584f) * ((float)cmd->yawmove * -0.007874016f);
	float pair[4];
	_mm_storeu_ps(pair, Store_SinCosPair(yaw, pitch * 0.017453292f));
	const float sy = pair[0], cy = pair[1], sp = pair[2], cp = pair[3];
	vec3_t missile[3], rotated[3];
	AnglesToAxis(angles, missile);
	for (int i = 0; i < 3; ++i)
	{
		rotated[0][i] = missile[1][i] * -sy + missile[0][i] * (cp * cy) + missile[2][i] * (sp * cy);
		rotated[1][i] = missile[1][i] * cy + missile[0][i] * (cp * sy) + missile[2][i] * (sp * sy);
		rotated[2][i] = missile[2][i] * cp - missile[0][i] * sp;
	}
	AxisToAngles(rotated, angles);
	const float turns = angles.x * (1.0f / 360.0f);
	const float biased = turns + 0.5f;
	const int whole = _mm_cvttss_si32(_mm_set_ss(biased));
	const float nearest = whole == (int)0x80000000 ? biased : (float)(whole - ((float)whole > biased));
	const float normalized = (turns - nearest) * 360.0f;
	angles.x = normalized >= 87.0f ? 87.0f : normalized > 1.0f ? normalized : 1.0f;
}

// 0093E9D0  bg_misc.cpp:3364 (140622F30). Try sliding along either axis before resetting
// the camera and cancelling its velocity.
void BG_ClipCameraToHeliPatch(vec3_t &origin, vec3_t &oldpos, vec3_t &velocity, vec3_t *breachPos)
{
	if (num_heli_height_lock_patches <= 0)
		return;
	float height;
	const bool oldposValid = CM_GetHeliHeight(oldpos, 3000.0f, &height, false);
	if (CM_GetHeliHeight(origin, 3000.0f, &height, false))
		return;
	vec3_t trial = origin;
	trial.x = oldpos.x;
	if (CM_GetHeliHeight(trial, 3000.0f, &height, false))
	{
		origin.x = oldpos.x;
		return;
	}
	trial = origin;
	trial.y = oldpos.y;
	if (CM_GetHeliHeight(trial, 3000.0f, &height, false))
	{
		origin.y = oldpos.y;
		return;
	}
	if (oldposValid)
	{
		origin = oldpos;
		velocity = {};
	}
	else if (breachPos)
	{
		origin = *breachPos;
		velocity = {};
		if (CM_GetHeliHeight(origin, 3000.0f, &height, false))
			origin.z = height - 1.0f;
	}
}

extern const dvar_t *player_view_pitch_up;
extern const int serverOnlyEvents[];
extern const int singleClientEvents[];
void AddLeanToPosition(vec3_t &position, float fViewYaw, float fLeanFrac);  // Store fixes roll and distance to 16 and 20.

static bool FilterPlayerEvent(int event, const int *list)
{
	for (; *list > 0; ++list)
		if (event == *list)
			return true;
	return false;
}

// 0093F250  bg_misc.cpp:2151 (1406201F0). The player event handler sees each event before
// the exclusions which determine what is broadcast in the entity state.
void BG_PlayerToEntityProcessEvents_Internal(entityState_s *s, unsigned char handler, short *eventSequence,
                                            short *oldEventSequence, int *events, unsigned int *eventParms)
{
	int old = *oldEventSequence;
	if (old > *eventSequence + 64)
		old = (short)(old - 256);
	// B0537: if more than four events accumulated, the loop revisits overwritten ring slots.
	for (int i = old; i < *eventSequence; ++i)
	{
		const int event = events[i & 3];
		const unsigned int parm = eventParms[i & 3];
		if (pmoveHandlers[handler].playerEvent)
			pmoveHandlers[handler].playerEvent(s->number, event);
		if (FilterPlayerEvent(event, serverOnlyEvents) || FilterPlayerEvent(event, singleClientEvents) || !event)
			continue;
		const int slot = s->eventSequence & 3;
		s->events[slot] = (unsigned char)event;
		s->eventParms[slot] = parm;
		s->eventSequence = (s->eventSequence + 1) & 0xFF;
	}
	*oldEventSequence = *eventSequence;
}

// 0093D490  bg_misc.cpp:2348 (140620760)
void BG_PlayerToEntitySetTrajectory(playerState_s *ps, entityState_s *s, int snap)
{
	auto &pos = s->lerp.pos;
	auto &apos = s->lerp.apos;
	pos.trType = apos.trType = TR_INTERPOLATE;
	pos.trTime = pos.trDuration = apos.trTime = apos.trDuration = 0;
	pos.trDelta = apos.trDelta = {};
	pos.trBase = ps->origin;
	if (!(ps->eFlags & 0x300) && ps->vehicleState.entity == ENTITYNUM_NONE)
		apos.trBase = ps->viewangles;
	s->lerp.u.player.movementDir = (short)ps->movementDir;
	if (snap)
	{
		auto roundCoord = [](float value)
		{
			return (float)_mm_cvttss_si32(_mm_set_ss(value + (value >= 0.0f ? 0.5f : -0.5f)));
		};
		for (int i = 0; i < 3; ++i)
		{
			pos.trBase[i] = roundCoord(pos.trBase[i]);
			apos.trBase[i] = roundCoord(apos.trBase[i]);
		}
	}
}

// 00940520  bg_misc.cpp:2755 (140621AA0)
void BG_GetPlayerViewOrigin(const playerState_s *ps, vec3_t &origin, int time)
{
	origin = ps->origin;
	origin.z += ps->viewHeightCurrent;
	const float halfCycle = (float)(ps->bobCycle & 255) * (3.1415927f / 255.0f);
	const float cycle = halfCycle + halfCycle + 6.2831855f;
	float speed;
	if (!(ps->pm_flags & 8))
		speed = __builtin_sqrtf(ps->velocity.x * ps->velocity.x + ps->velocity.y * ps->velocity.y);
	else
		speed = time - ps->jumpTime < 500 ? 0.0f : ps->velocity.z;

	origin.z += BG_CalculateViewMovement_VerticalBobFactor(ps, cycle, speed);
	const float horizontal = BG_CalculateViewMovement_HorizontalBobFactor(ps, cycle, speed);
	vec3_t right;
	AngleVectors(ps->viewangles, nullptr, &right, nullptr);
	for (int i = 0; i < 3; ++i)
		origin[i] += right[i] * horizontal;
	if (!(ps->eFlags & EF_VEHICLE_DRIVER))
		AddLeanToPosition(origin, ps->viewangles.y, ps->leanf);
	if (origin.z < ps->origin.z + 8.0f)
		origin.z = ps->origin.z + 8.0f;
}

// 0093D6F0  bg_misc.cpp:2863 (140621C10)
void BG_ApplyLinkAngles(const vec3_t &linkAngles, vec3_t &viewangles)
{
	vec3_t link[3], view[3], relative[3], temp;
	AnglesToAxis(linkAngles, link);
	AnglesToAxis(viewangles, view);
	for (int row = 0; row < 3; ++row)
		for (int col = 0; col < 3; ++col)
			relative[row][col] = view[row].x * link[col].x + view[row].y * link[col].y + view[row].z * link[col].z;
	AxisToAngles(relative, temp);
	const float pitchUp = Dvar_GetFloat(player_view_pitch_up);
	viewangles.z = viewangles.x < -90.0f && pitchUp > 85.0f ? -temp.z - 180.0f : -temp.z;
}
#endif
#endif
