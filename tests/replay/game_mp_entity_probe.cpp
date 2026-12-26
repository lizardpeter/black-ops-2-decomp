// Observe entity lookup, argument reads, script vectors and all bytes of the entity and optional player state.
#include "game/g_script.h"
#include <cstring>
#include <initializer_list>

#define MS __attribute__((ms_abi))
void ScrCmd_SetVisibleToAll(scr_entref_t);
void ScrCmd_SetForceNoCull(scr_entref_t);
void ScrCmd_RemoveForceNoCull(scr_entref_t);
void ScrCmd_SetInvisibleToAll(scr_entref_t);
void ScrCmd_AllowTacticalInsertion(scr_entref_t);
void ScrCmd_AllowBotTargetting(scr_entref_t);
void ScrCmd_GetOrigin(scr_entref_t);
void ScrCmd_GetAngles(scr_entref_t);
void ScrCmd_GetMins(scr_entref_t);
void ScrCmd_GetMaxs(scr_entref_t);
void ScrCmd_GetAbsMins(scr_entref_t);
void ScrCmd_GetAbsMaxs(scr_entref_t);
void ScrCmd_GetEyeApprox(scr_entref_t);
void ScrCmd_SetMaxHealth(scr_entref_t);
void ScrCmd_MakeUnusable(scr_entref_t);
void ScrCmd_Show(scr_entref_t);
void ScrCmd_Ghost(scr_entref_t);
void ScrCmd_GhostInDemo(scr_entref_t);
void ScrCmd_ShowInDemo(scr_entref_t);
void ScrCmd_LaserOn(scr_entref_t);
void ScrCmd_LaserOff(scr_entref_t);
void GScr_SetHintLowPriority(scr_entref_t);

static void (*const methods[])(scr_entref_t) = {
	ScrCmd_SetVisibleToAll,
	ScrCmd_SetForceNoCull,
	ScrCmd_RemoveForceNoCull,
	ScrCmd_SetInvisibleToAll,
	ScrCmd_AllowTacticalInsertion,
	ScrCmd_AllowBotTargetting,
	ScrCmd_GetOrigin,
	ScrCmd_GetAngles,
	ScrCmd_GetMins,
	ScrCmd_GetMaxs,
	ScrCmd_GetAbsMins,
	ScrCmd_GetAbsMaxs,
	ScrCmd_GetEyeApprox,
	ScrCmd_SetMaxHealth,
	ScrCmd_MakeUnusable,
	ScrCmd_Show,
	ScrCmd_Ghost,
	ScrCmd_GhostInDemo,
	ScrCmd_ShowInDemo,
	ScrCmd_LaserOn,
	ScrCmd_LaserOff,
	GScr_SetHintLowPriority,
};

struct State
{
	gentity_t entity;
	gclient_t player;
	scr_entref_t reference;
	unsigned lookups;
	unsigned arguments;
	unsigned vectors;
	vec3_t result;
};
static State state, initial, expected;
static int argument;

gentity_t *GetEntity(scr_entref_t ref)
{
	++state.lookups;
	state.reference = ref;
	return &state.entity;
}
int Scr_GetInt(scriptInstance_t inst, unsigned index)
{
	state.arguments += 1 + inst * 16 + index;
	return argument;
}
void Scr_AddVector(scriptInstance_t inst, const vec3_t &v)
{
	state.vectors += 1 + inst;
	state.result = v;
}

extern "C" MS gentity_t *Entity(scr_entref_t ref) { return GetEntity(ref); }
extern "C" MS int Integer(scriptInstance_t inst, unsigned index) { return Scr_GetInt(inst, index); }
extern "C" MS void Vector(scriptInstance_t inst, const vec3_t &v) { Scr_AddVector(inst, v); }

extern "C" int CheckEntity(unsigned char *image, const unsigned *rvas)
{
	unsigned random = 0x230414;
	auto next = [&]() { return random = random * 1664525u + 1013904223u; };
	for (int seed = 0; seed < 128; ++seed)
	{
		auto &ent = initial.entity;
		ent.s.eType = seed & 1 ? ET_VEHICLE : ET_GENERAL;
		ent.s.lerp.eFlags = next();
		ent.s.lerp.eFlags2 = next();
		ent.s.clientMask[0] = next();
		ent.contents = next();
		ent.spawnflags = next();
		ent.flags = next();
		ent.health = next();
		ent.maxHealth = next();
		ent.client = seed & 2 ? &state.player : nullptr;
		initial.player.ps.eFlags = next();
		initial.player.ps.eFlags2 = next();
		initial.player.ps.stats[2] = next();
		initial.player.maxHealth = next();
		for (auto *v : {&ent.currentOrigin, &ent.currentAngles, &ent.mins, &ent.maxs, &ent.absmin, &ent.absmax})
			for (float &component : v->v)
				component = static_cast<int>(next()) * 0.0001f;
		argument = seed & 4 ? next() : 0;
		scr_entref_t ref = {static_cast<unsigned short>(seed * 13), static_cast<unsigned short>(seed % 6), seed - 1};
		for (unsigned i = 0; i < sizeof(methods) / sizeof(methods[0]); ++i)
		{
			memcpy(&state, &initial, sizeof(state));
			reinterpret_cast<void (MS *)(scr_entref_t)>(image + rvas[i])(ref);
			memcpy(&expected, &state, sizeof(state));
			memcpy(&state, &initial, sizeof(state));
			methods[i](ref);
			if (memcmp(&state, &expected, sizeof(state)))
				return i + 1;
		}
	}
	return 0;
}
