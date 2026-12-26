// Compare the transformed points bitwise, including arbitrary axes and ratios outside the bounds.
// Give the sentient a distinct entity so reading the original entity instead changes the result.
#include "game_mp_script_probe.h"
#include "game_mp/g_weapon_parms_store.h"

void ScrCmd_GetPointInBounds(scr_entref_t);
void ScrCmd_GetVelocity(scr_entref_t);
void GScr_ShootUp(scr_entref_t);
void GScr_GetWeaponForwardDir(scr_entref_t);
void GScr_GetWeaponMuzzlePoint(scr_entref_t);
void GScr_PredictGrenade(scr_entref_t);
void GScr_IsOnGround(scr_entref_t);

static void (*const methods[])(scr_entref_t) = {
	ScrCmd_GetPointInBounds,
	ScrCmd_GetVelocity,
	GScr_ShootUp,
	GScr_GetWeaponForwardDir,
	GScr_GetWeaponMuzzlePoint,
	GScr_PredictGrenade,
	GScr_IsOnGround,
};
WeaponVariantDef *bg_weaponVariantDefs[256];
static WeaponVariantDef variant;
static WeaponDef weaponDef;
static gclient_t client;
static vehicle_t vehicle;
static actor_t actor;
static gentity_t other;
static sentient_t sentient;
static vec3_t axes[3];
static int landing;
struct State
{
	gentity_t entity;
	vec3_t vector;
	int selected;
	int added;
	int predicted;
	int evaluated;
	int rotated;
	int calc;
	ScriptResult vm;
};
static State state, initial, expected;

gentity_t *GetEntity(scr_entref_t ref)
{
	state.selected = ref.entnum;
	return &state.entity;
}
void Scr_AddVector(scriptInstance_t inst, const vec3_t &point)
{
	state.added = inst + 1;
	state.vector = point;
}
void AnglesToAxis(const vec3_t &angles, vec3_t *const axis)
{
	state.rotated = &angles == &state.entity.currentAngles ? 1 : -1;
	memcpy(axis, axes, sizeof(axes));
}
void BG_EvaluateTrajectory(const trajectory_t *pos, int time, vec3_t &result)
{
	state.evaluated = pos == &state.entity.s.lerp.pos && time == level.time && &result == &state.entity.currentOrigin ? 1 : -1;
	result = {{83, 71, 31}};
}
void G_CalcMuzzlePoints(const gentity_t *entity, weaponParms *wp, int shots)
{
	state.calc = entity == &state.entity && wp->weapon.weaponData == entity->s.weapon.weaponData &&
	             wp->weapVariantDef == &variant && wp->weapDef == &weaponDef ? shots : -1;
	wp->forward = {{0.6f, 0.8f, 0.0f}};
	wp->muzzleTrace = {{413, 11, 78}};
}
int G_PredictMissile(gentity_t *entity, int duration, vec3_t &point, int bounce, int *rest)
{
	state.predicted = entity == &state.entity && duration == 3000 && bounce == 1 ? 1 : -1;
	point = {{27, -61, 39}};
	*rest = 37;
	return landing;
}

extern "C" MS gentity_t *Entity(scr_entref_t ref) { return GetEntity(ref); }
extern "C" MS void PushVector(scriptInstance_t inst, const vec3_t &point) { Scr_AddVector(inst, point); }
extern "C" MS void Axis(const vec3_t &angles, vec3_t *axis) { AnglesToAxis(angles, axis); }
extern "C" MS void Trajectory(const trajectory_t *pos, int time, vec3_t &result) { BG_EvaluateTrajectory(pos, time, result); }
extern "C" MS void Calc(const gentity_t *entity, weaponParms *wp, int shots) { G_CalcMuzzlePoints(entity, wp, shots); }
// Two arguments constant-folded into the Store callee.
extern "C" MS int Predict(gentity_t *entity, int, vec3_t &land, int, int *rest)
{
	return G_PredictMissile(entity, 3000, land, 1, rest);
}

extern "C" int CheckScript(unsigned char *image, const unsigned *offsets, const unsigned *rvas)
{
	auto binary = Context(image, offsets);
	auto source = Context(nullptr, offsets);
	unsigned random = 0x78B124;
	auto next = [&]() { return random = random * 1664525u + 1013904223u; };
	auto fraction = [&]() { return static_cast<int>(next()) / 1092312100.0f; };
	auto vector = [&]() { return vec3_t{{fraction(), fraction(), fraction()}}; };
	const scr_entref_t ref = {27, 0, 412};
	const int ground[] = {1022, 1023, 0, 21};
	const int flags[] = {0, 0x100, 0x200, 0x4000, 0x400, 0x8000};
	for (int seed = 0; seed < 384; ++seed)
	{
		level.time = binary.game->time = next();
		for (auto &axis : axes)
			axis = vector();
		landing = seed % 3 - 1;
		client.ps.velocity = vector();
		vehicle.phys.vel = vector();
		actor.Physics.vVelocity = vector();
		sentient.ent = &other;
		other.actor = seed & 8 ? &actor : nullptr;
		other.vehicle = seed & 16 ? &vehicle : nullptr;
		other.client = &client;
		auto &entity = initial.entity;
		entity.s.lerp.pos.trDelta = vector();
		entity.client = seed & 1 ? &client : nullptr;
		entity.vehicle = seed & 2 ? &vehicle : nullptr;
		entity.sentient = seed & 4 ? &sentient : nullptr;
		entity.actor = &actor;
		entity.s.groundEntityNum = ground[(seed >> 1) & 3];
		client.ps.groundEntityNum = ground[(seed >> 3) & 3];
		client.ps.eFlags = flags[(seed >> 1) % 6];
		entity.mins = vector();
		entity.maxs = vector();
		entity.currentOrigin = vector();
		entity.currentAngles = vector();
		entity.s.weapon.weaponData = next();
		bg_weaponVariantDefs[entity.s.weapon.weaponIdx] = &variant;
		variant.weapDef = &weaponDef;
		memcpy(image + offsets[4], bg_weaponVariantDefs, sizeof(bg_weaponVariantDefs));
		args.count = seed % 4;
		args.integers[0] = seed % 3 - 1;
		for (int i = 0; i < 3; ++i)
			args.numbers[i] = seed % 7 == 0 ? 0.0f : fraction();
		for (unsigned i = 0; i < sizeof(methods) / sizeof(methods[0]); ++i)
		{
			memcpy(&state, &initial, sizeof(state));
			RunScript(binary, methods[i], image + rvas[i], ref);
			state.vm = result;
			memcpy(&expected, &state, sizeof(state));
			memcpy(&state, &initial, sizeof(state));
			RunScript(source, methods[i], nullptr, ref);
			state.vm = result;
			if (memcmp(&state, &expected, sizeof(state)))
				return (i + 1) * 1000 + seed;
		}
	}
	return 0;
}
