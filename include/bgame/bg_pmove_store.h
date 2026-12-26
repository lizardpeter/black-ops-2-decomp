// bgame/bg_pmove.h: the player movement's working state (pmove_t), Store x64 layout; only the fields reconstructed
// code uses. The server PDB's is 0xC80 bytes with 0x44-byte commands.
#pragma once
#include "bgame/bg_public.h"
#include "universal/q_shared.h"

struct playerProximity_t;  // name made up: what the movement's traces found near the player (pmove_t +0x270)

// physics/gjkcc_pmove: one player's collision queries during a Pmove. The two objects it may be given are unused here.
struct gjkcc_input_t
{
	unsigned int gjkcc_id;
	bool is_server_thread;
	playerProximity_t *proximity_data;
	int proximity_mask;
	int m_ent_num;
	unsigned int m_gjk_query_flags;
	const void *m_gjk_cg;
	const void *m_mat;
	void *create_info;
};
static_assert(sizeof(gjkcc_input_t) == 0x38, "gjkcc_input_t (Store)");
static_assert(__builtin_offsetof(gjkcc_input_t, m_gjk_cg) == 0x20, "gjkcc_input_t (Store)");  // 14063078E

enum
{
	PMOVE_HANDLER_CLIENT = 0,
	PMOVE_HANDLER_SERVER = 1,
};

struct pmove_t
{
	playerState_s *ps;
	usercmd_s cmd;
	usercmd_s oldcmd;
	int tracemask;
	int numtouch;
	unsigned char unknown88[0x108 - 0x88];  // touchents
	int numGlassTouch;
	unsigned char unknown10C[0x248 - 0x10C];  // glassTouch .. mantleDuration
	int viewChangeTime;
	float viewChange;  // a step's height, for the view to climb smoothly
	unsigned char unknown250[0x260 - 0x250];  // vehicleAngles, vehAnimState
	unsigned char handler;
	int localClientNum;
	gjkcc_input_t *m_gjkcc_input;
	unsigned char proximity_data[0x15D0 - 0x270];  // playerProximity_t
};
static_assert(__builtin_offsetof(pmove_t, cmd) == 0x8 && __builtin_offsetof(pmove_t, oldcmd) == 0x44, "pmove_t (Store)");
static_assert(__builtin_offsetof(pmove_t, tracemask) == 0x80 && __builtin_offsetof(pmove_t, handler) == 0x260, "pmove_t (Store)");
static_assert(__builtin_offsetof(pmove_t, numGlassTouch) == 0x108, "pmove_t (Store)");
static_assert(__builtin_offsetof(pmove_t, m_gjkcc_input) == 0x268, "pmove_t (Store)");
static_assert(sizeof(pmove_t) == 0x15D0, "pmove_t (Store)");  // cg_pmove's stride, 140123BD1

// What one PmoveSingle works out and passes on.
struct pml_t
{
	vec3_t forward;
	vec3_t right;
	vec3_t up;
	float frametime;  // the step in seconds
	int msec;
	int walking;
	int groundPlane;
	int almostGroundPlane;
	unsigned char unknown38[0x9C - 0x38];  // groundTrace .. previous_velocity
	unsigned int holdrand;
};
static_assert(__builtin_offsetof(pml_t, almostGroundPlane) == 0x34, "pml_t.almostGroundPlane");
static_assert(__builtin_offsetof(pml_t, holdrand) == 0x9C, "pml_t.holdrand");  // 14064DD4B
static_assert(__builtin_offsetof(pml_t, msec) == 0x28, "pml_t.msec");

enum
{
	// playerState_s.pm_flags; the names are descriptive, from the functions that set and test them
	PMF_ADS = 0x40,
	PMF_KNOCKBACK = 0x100,
	PMF_MELEE_CHARGE = 0x20000,
	PMF_DTP = 0x200000,           // diving to prone

	// playerState_s.weaponstate (weaponstate_t); the names are descriptive, from what PM_Weapon does with them
	WEAPONSTATE_READY = 0,
	WEAPONSTATE_RAISING = 1,
	WEAPONSTATE_RAISING_ALT = 2,
	WEAPONSTATE_DROPPING = 3,
	WEAPONSTATE_DROPPING_QUICK = 4,
	WEAPONSTATE_DROPPING_ALT = 5,
	WEAPONSTATE_FIRING = 6,
	WEAPONSTATE_FIRING_LAST = 7,
	WEAPONSTATE_RECHAMBERING = 8,
	WEAPONSTATE_RELOAD_FIRST = 0xB,   // 0xB to 0x12: every part of a reload
	WEAPONSTATE_RELOAD_LAST = 0x12,
	WEAPONSTATE_MELEE_INIT = 0x13,
	WEAPONSTATE_MELEE_FIRE = 0x14,
	WEAPONSTATE_MELEE_END = 0x15,
	WEAPONSTATE_OFFHAND_FIRST = 0x16,  // 0x16 to 0x1D: every part of a grenade or a piece of equipment
	WEAPONSTATE_OFFHAND_LAST = 0x1D,
	WEAPONSTATE_CONTINUOUS_FIRE = 0x28,
	WEAPONSTATE_DUAL_WIELD_FIRST = 0x3C,  // 0x3C to 0x3F: both triggers' shot counts are looked at
	WEAPONSTATE_DUAL_WIELD_LAST = 0x3F,

	PWF_TRIGGER_PENDING = 0x400,  // playerState_s.weapFlags: a pull that has not become a shot yet
	PWF_TRIGGER_PENDING_LEFT = 0x800,
	WEAPANIM_TOGGLE = 0x400,      // playerState_s.weapAnim: flipped to start the same animation again

	// playerState_s.perks, by what they speed up
	PERK_FAST_EQUIPMENT_USE = 0x10,
	PERK_FAST_MELEE = 0x13,
	PERK_FAST_RELOAD = 0x14,
	PERK_FAST_TOSS = 0x15,
	PERK_FAST_WEAPON_SWITCH = 0x16,
	PERK_RATE_OF_FIRE = 0x34,
};

void PmoveSingle(pmove_t *pm);
void Pmove(pmove_t *pm);
int PM_GetEffectiveStance(const playerState_s *ps);
void PM_MeleeChargeClear(playerState_s *ps);
bool PM_IsValidCharge(pmove_t *pm);
int BG_CalcBob(pmove_t *pm, pml_t *pml, int bobCycle, float bobmove);
float PM_GetMaxSpeed(pmove_t *pm, int walking, int sprinting);
int PM_Weapon_WeaponTimeAdjust(pmove_t *pm, pml_t *pml);
