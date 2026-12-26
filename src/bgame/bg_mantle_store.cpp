// bgame/bg_mantle.cpp (CoDMPServer_PC: bg_mantle.obj)
//
// Climbing over and onto things. So far its dvars and the check a movement makes, Store builds.
#ifdef T6_STORE
#define T6_SOURCE "bgame/bg_mantle.cpp"

#include "bgame/bg_collision_store.h"
#include "bgame/bg_pmove_store.h"
#include "bgame/bg_weapons_store.h"
#include "t6_static.h"
#include "universal/dvar.h"

T6_GLOBAL const dvar_t *mantle_enable;
T6_GLOBAL const dvar_t *mantle_debug;
T6_GLOBAL const dvar_t *mantle_check_range;
T6_GLOBAL const dvar_t *mantle_adjustment_tu;
T6_GLOBAL const dvar_t *mantle_check_range_tu;
T6_GLOBAL const dvar_t *mantle_check_radius;
T6_GLOBAL const dvar_t *mantle_check_angle;
T6_GLOBAL const dvar_t *mantle_check_glass_extra_range;
T6_GLOBAL const dvar_t *mantle_view_yawcap;
T6_GLOBAL const dvar_t *mantle_weapon_height;
T6_GLOBAL const dvar_t *mantle_weapon_anim_height;
T6_GLOBAL const dvar_t *prone_bipod_enable;
T6_GLOBAL const dvar_t *hatch_mantle_up;
T6_GLOBAL const dvar_t *hatch_mantle_fwd;

// The climbs there are animations for, highest first
struct MantleAnimTransition
{
	int upAnimIndex;
	int overAnimIndex;
	float height;
};
T6_STATIC MantleAnimTransition s_mantleTrans[] T6_AT("", "s_mantleTrans");

// What a mantle found (0x38 bytes in the server's PDB, but its Mantle_Check clears 0x3C as well)
struct MantleResults
{
	vec3_t dir;
	vec3_t startPos;
	vec3_t ledgePos;
	vec3_t endPos;
	int flags;
	int duration;
	int unknown38;
};
static_assert(sizeof(MantleResults) == 0x3C, "MantleResults (Store)");  // 14061B4B3

enum
{
	// trace_t.sflags and the MantleResults.flags they become; names made up, since what each asks for isn't known yet
	SURF_MANTLE_1 = 0x8000000,
	SURF_MANTLE_2 = 0x4000000,
	SURF_MANTLE_20 = 0x10000000,

	MANTLE_FLAG_1 = 0x1,
	MANTLE_FLAG_2 = 0x2,
	MANTLE_FLAG_20 = 0x20,
};

bool Hatch_Check(pmove_t *pm, pml_t *pml);
bool Mantle_FindMantleSurface(pmove_t *pm, pml_t *pml, trace_t *trace, vec3_t &mantleDir);
bool Mantle_CheckLedge(pmove_t *pm, pml_t *pml, MantleResults *mresults, float height);
void Mount_CheckProne(pmove_t *pm, pml_t *pml);

// 009354B0  bg_mantle.cpp:172 (140618800). The Store has no descriptions, and forgets vehicle_push_during_mantle.
void Mantle_RegisterDvars()
{
	mantle_enable = _Dvar_RegisterBool("mantle_enable", true, 0x1180, "");
	mantle_debug = _Dvar_RegisterBool("mantle_debug", false, 0x80, "");
	mantle_check_range = _Dvar_RegisterFloat("mantle_check_range", 20.0f, 0.0f, 128.0f, 0x180, "");
	mantle_adjustment_tu = _Dvar_RegisterBool("mantle_adjustment_tu", true, 0x180, "");  // not in Zombies on the server
	mantle_check_range_tu = _Dvar_RegisterFloat("mantle_check_range_mp", 10.0f, 0.0f, 128.0f, 0x180, "");
	mantle_check_radius = _Dvar_RegisterFloat("mantle_check_radius", 0.1f, 0.0f, 15.0f, 0x180, "");
	mantle_check_angle = _Dvar_RegisterFloat("mantle_check_angle", 60.0f, 0.0f, 180.0f, 0x180, "");
	mantle_check_glass_extra_range = _Dvar_RegisterFloat("mantle_check_glass_extra_range", 10.0f, 0.0f, 32.0f, 0x180, "");
	mantle_view_yawcap = _Dvar_RegisterFloat("mantle_view_yawcap", 60.0f, 0.0f, 180.0f, 0x180, "");
	mantle_weapon_height = _Dvar_RegisterFloat("mantle_weapon_height", 39.0f, 0.0f, s_mantleTrans[0].height, 0x180, "");
	mantle_weapon_anim_height = _Dvar_RegisterFloat("mantle_weapon_anim_height", 32.0f, 0.0f, s_mantleTrans[0].height, 0x180, "");
	_Dvar_RegisterBool("vehicle_push_during_mantle", true, 0x180, "");
	prone_bipod_enable = _Dvar_RegisterBool("prone_bipod_enable", true, 0x180, "");
	hatch_mantle_up = _Dvar_RegisterFloat("hatch_mantle_up", 10.0f, -256.0f, 256.0f, 0x180, "");
	hatch_mantle_fwd = _Dvar_RegisterFloat("hatch_mantle_fwd", 44.0f, -256.0f, 256.0f, 0x180, "");
}

// Mantle_DebugPrint, inlined: the Store still asks for mantle_debug, but prints nothing
static void Mantle_DebugPrint()
{
	Dvar_GetBool(mantle_debug);
}

// 00938230  bg_mantle.cpp:1227 (14061B350): starts a climb if there is something to climb in front of the player, or
// sets up a bipod for one lying down
void Mantle_Check(pmove_t *pm, pml_t *pml)
{
	Mantle_DebugPrint();
	pm->ps->mantleFlags &= ~0x100;
	pm->ps->mountAvailable = false;
	if (!Dvar_GetBool(mantle_enable))
	{
		Mantle_DebugPrint();
		return;
	}
	playerState_s *ps = pm->ps;
	ps->mantleFlags &= ~0x90;
	if (ps->pm_type >= 10 || (ps->pm_flags & 4))
	{
		Mantle_DebugPrint();
		return;
	}
	if (ps->eFlags & 0xC)  // crouching or lying down
	{
		if ((ps->eFlags & 8) && Dvar_GetBool(prone_bipod_enable))
			Mount_CheckProne(pm, pml);
		Mantle_DebugPrint();
		return;
	}
	if (Hatch_Check(pm, pml))
		return;
	trace_t trace;
	trace.normal[0] = trace.normal[1] = trace.normal[2] = trace.normal[3] = 0.0f;
	vec3_t mantleDir;
	if (!Mantle_FindMantleSurface(pm, pml, &trace, mantleDir))
		return;
	MantleResults results = {};
	results.dir = mantleDir;
	results.startPos = ps->origin;
	if (trace.sflags & SURF_MANTLE_1)
		results.flags |= MANTLE_FLAG_1;
	else if (trace.sflags & SURF_MANTLE_2)
		results.flags |= MANTLE_FLAG_2;
	if (trace.sflags & SURF_MANTLE_20)
		results.flags |= MANTLE_FLAG_20;
	if (!Mantle_CheckLedge(pm, pml, &results, 60.0f) && !Mantle_CheckLedge(pm, pml, &results, 40.0f))
		Mantle_CheckLedge(pm, pml, &results, 20.0f);
}

// 00936DB0  bg_mantle.cpp:1478 (14061B8C0), with Mantle_IsWeaponInactive inlined.
bool Mantle_IsWeaponEquipped(const playerState_s *ps)
{
	return (ps->pm_flags & 4) && (!Dvar_GetBool(mantle_enable) || (ps->mantleFlags & 0x40));
}

// 00936DF0  bg_mantle.cpp:1487 (14061B920)
bool Mantle_DoAnim(const playerState_s *ps)
{
	return s_mantleTrans[ps->mantleTransIndex].height > Dvar_GetFloat(mantle_weapon_anim_height);
}

// 00936EF0  bg_mantle.cpp:1521 (14061BA40)
bool Mount_CanPlayerDeployTurret(playerState_s *ps)
{
	const int state = ps->weaponstate;
	if ((state >= 11 && state <= 21) || (state >= 1 && state <= 5) ||
	    (state >= 36 && state <= 38) || (state >= 44 && state <= 46) ||
	    (state >= 22 && state <= 29) || (state >= 30 && state <= 34))
		return false;
	if ((ps->eFlags & 0x300) || BG_GetAmmoInClip(ps, ps->weapon) <= 0)
		return false;
	int flags = ps->pm_flags;
	if (flags & 1)
		flags &= ~0x4000;
	return !(flags & 0x2E00C);
}
#endif
