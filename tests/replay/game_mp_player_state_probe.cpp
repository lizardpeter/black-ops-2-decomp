// Replay player methods with the engine's original entity checks, capturing both object errors and state changes.
#include "game/g_script.h"
#include <csetjmp>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#define MS __attribute__((ms_abi))
void PlayerCmd_setPlayerRenderOptions(scr_entref_t);
void PlayerCmd_forceOffhandEnd(scr_entref_t);
void PlayerCmd_setCurrentWeaponSpinLerp(scr_entref_t);
void PlayerCmd_SetVelocity(scr_entref_t);
void PlayerCmd_sprintUpRequired(scr_entref_t);
void PlayerCmd_PlayerKnockback(scr_entref_t);
void PlayerCmd_setEnterTime(scr_entref_t);
void PlayerCmd_SetClientThirdPerson(scr_entref_t);
void PlayerCmd_FreezeControls(scr_entref_t);
void PlayerCmd_FreezeControlsAllowLook(scr_entref_t);
void PlayerCmd_DisableUsability(scr_entref_t);
void PlayerCmd_EnableUsability(scr_entref_t);
void PlayerCmd_DisableWeapons(scr_entref_t);
void PlayerCmd_EnableWeapons(scr_entref_t);
void PlayerCmd_DisableOffhandWeapons(scr_entref_t);
void PlayerCmd_EnableOffhandWeapons(scr_entref_t);
void PlayerCmd_DisableWeaponCycling(scr_entref_t);
void PlayerCmd_EnableWeaponCycling(scr_entref_t);
void PlayerCmd_ResetSpreadOverride(scr_entref_t);
void PlayerCmd_EndLocationSelection(scr_entref_t);
void PlayerCmd_ClearPerks(scr_entref_t);
void PlayerCmd_EnableInvulnerability(scr_entref_t);
void PlayerCmd_DisableInvulnerability(scr_entref_t);
void PlayerCmd_WeaponLockFree(scr_entref_t);
void PlayerCmd_WeaponLockTargetTooClose(scr_entref_t);
void PlayerCmd_WeaponLockNoClearance(scr_entref_t);
void PlayerCmd_LinkGuidedMissileCamera(scr_entref_t);
void PlayerCmd_UnlinkGuidedMissileCamera(scr_entref_t);
void PlayerCmd_GPSJammerActive(scr_entref_t);
void PlayerCmd_GPSJammerInactive(scr_entref_t);
void PlayerCmd_DualGrenadesActive(scr_entref_t);
void PlayerCmd_DualGrenadesInactive(scr_entref_t);
void PlayerCmd_SpawnProtectionActive(scr_entref_t);
void PlayerCmd_SpawnProtectionInactive(scr_entref_t);
void PlayerCmd_SetPlacementHint(scr_entref_t);

static void (*const methods[])(scr_entref_t) = {
	PlayerCmd_setPlayerRenderOptions,
	PlayerCmd_forceOffhandEnd,
	PlayerCmd_setCurrentWeaponSpinLerp,
	PlayerCmd_SetVelocity,
	PlayerCmd_sprintUpRequired,
	PlayerCmd_PlayerKnockback,
	PlayerCmd_setEnterTime,
	PlayerCmd_SetClientThirdPerson,
	PlayerCmd_FreezeControls,
	PlayerCmd_FreezeControlsAllowLook,
	PlayerCmd_DisableUsability,
	PlayerCmd_EnableUsability,
	PlayerCmd_DisableWeapons,
	PlayerCmd_EnableWeapons,
	PlayerCmd_DisableOffhandWeapons,
	PlayerCmd_EnableOffhandWeapons,
	PlayerCmd_DisableWeaponCycling,
	PlayerCmd_EnableWeaponCycling,
	PlayerCmd_ResetSpreadOverride,
	PlayerCmd_EndLocationSelection,
	PlayerCmd_ClearPerks,
	PlayerCmd_EnableInvulnerability,
	PlayerCmd_DisableInvulnerability,
	PlayerCmd_WeaponLockFree,
	PlayerCmd_WeaponLockTargetTooClose,
	PlayerCmd_WeaponLockNoClearance,
	PlayerCmd_LinkGuidedMissileCamera,
	PlayerCmd_UnlinkGuidedMissileCamera,
	PlayerCmd_GPSJammerActive,
	PlayerCmd_GPSJammerInactive,
	PlayerCmd_DualGrenadesActive,
	PlayerCmd_DualGrenadesInactive,
	PlayerCmd_SpawnProtectionActive,
	PlayerCmd_SpawnProtectionInactive,
	PlayerCmd_SetPlacementHint,
};

gentity_t g_entities[MAX_GENTITIES];
scrVarPub_t gScrVarPub[SCRIPT_INSTANCE_MAX];
scrVmPub_t gScrVmPub[SCRIPT_INSTANCE_MAX];

struct State
{
	gentity_t entity;
	gclient_t player;
	unsigned reads;
	char message[96];
	int error;
};
static State state, initial, expected;
static int argument;
static jmp_buf onError;

int Scr_GetInt(scriptInstance_t inst, unsigned index)
{
	state.reads += 1 + index + inst * 8;
	return argument;
}
float Scr_GetFloat(scriptInstance_t inst, unsigned index)
{
	state.reads += 2 + index + inst * 8;
	return argument / 13.0f;
}
void Scr_GetVector(scriptInstance_t inst, unsigned index, vec3_t &v)
{
	state.reads += 3 + index + inst * 8;
	v.v[0] = 9.75f;
	v.v[1] = argument;
	v.v[2] = -11.5f;
}
char *va(const char *format, ...)
{
	static char result[96];
	va_list args;
	va_start(args, format);
	vsnprintf(result, sizeof(result), format, args);
	va_end(args);
	return result;
}
void Scr_SetErrorMessage(scriptInstance_t inst, const char *message)
{
	snprintf(state.message, sizeof(state.message), "%d %s", inst, message);
}
void Scr_ErrorInternal(scriptInstance_t inst)
{
	state.error = 1 + inst;
	longjmp(onError, 1);
}
extern "C" MS int Integer(scriptInstance_t inst, unsigned i) { return Scr_GetInt(inst, i); }
extern "C" MS float Number(scriptInstance_t inst, unsigned i) { return Scr_GetFloat(inst, i); }
extern "C" MS void Vector(scriptInstance_t inst, unsigned i, vec3_t &v) { Scr_GetVector(inst, i, v); }
extern "C" MS char *Format(const char *fmt, int n) { return va(fmt, n); }
extern "C" MS void Message(scriptInstance_t inst, const char *text) { Scr_SetErrorMessage(inst, text); }
extern "C" MS void Error(scriptInstance_t inst) { Scr_ErrorInternal(inst); }

static void Run(gentity_t *entities, unsigned i, scr_entref_t ref, unsigned char *original)
{
	memcpy(&state, &initial, sizeof(state));
	entities[ref.entnum] = state.entity;
	if (!setjmp(onError))
	{
		if (original)
			reinterpret_cast<void (MS *)(scr_entref_t)>(original)(ref);
		else
			methods[i](ref);
	}
	state.entity = entities[ref.entnum];
}

extern "C" int CheckPlayer(unsigned char *image, unsigned entities, const unsigned *rvas)
{
	unsigned random = 0x4208;
	auto next = [&]() { return random = random * 1664525u + 1013904223u; };
	for (int seed = 0; seed < 128; ++seed)
	{
		scr_entref_t ref = {static_cast<unsigned short>(seed % 18), static_cast<unsigned short>(seed == 0), -1};
		memset(&initial, 0, sizeof(initial));
		initial.entity.s.number = ref.entnum;
		initial.entity.flags = next();
		initial.entity.client = seed == 1 ? nullptr : &state.player;
		initial.player.flags = next();
		initial.player.perks[0] = next();
		initial.player.perks[1] = next();
		auto &ps = initial.player.ps;
		ps.commandTime = next();
		ps.eFlags = next();
		ps.eFlags2 = next();
		ps.pm_flags = next();
		ps.weapFlags = (static_cast<long long>(next() & 0x7FFFFFFF) << 32) | next();
		ps.weapLockFlags = next();
		ps.otherFlags = next();
		ps.locationSelectionInfo = next();
		ps.locationSelectionType = next();
		ps.sprintButtonUpRequired = next();
		ps.jumpTime = next();
		ps.weaponTime = next();
		ps.weaponDelay = next();
		ps.perks[0] = next();
		ps.perks[1] = next();
		ps.velocity.v[1] = 12.125f;
		argument = seed % 3 == 0 ? 0 : seed % 3 == 1 ? 1 : static_cast<int>(next());
		for (unsigned i = 0; i < sizeof(methods) / sizeof(methods[0]); ++i)
		{
			Run(reinterpret_cast<gentity_t *>(image + entities), i, ref, image + rvas[i]);
			memcpy(&expected, &state, sizeof(state));
			Run(g_entities, i, ref, nullptr);
			if (memcmp(&expected, &state, sizeof(state)))
				return (i + 1) * 1000 + seed;
		}
	}
	return 0;
}
