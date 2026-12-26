// bgame/bg_misc.cpp (CoDMPServer_PC: bg_misc.obj), Store builds.
#ifdef T6_STORE

#include "bgame/bg_weapons_store.h"
#include "game_mp/g_local_mp.h"
#include "qcommon/qcommon.h"
#include <math.h>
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
#endif
