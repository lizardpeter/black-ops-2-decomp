// The server methods mix GetEntity and GetPlayerEntity. Track the lookup used, return stack,
// script errors and all changes to the selected entity and player.
#include "game_mp_script_probe.h"

void Scr_SetPlayerCollision(scr_entref_t);
void ScrCmd_GetMoveSpeedScale(scr_entref_t);
void ScrCmd_GetCentroid(scr_entref_t);
void GScr_IsMartyrdomGrenade(scr_entref_t);
void GScr_GetEntityNumber(scr_entref_t);
void GScr_GetEntityType(scr_entref_t);
void GScr_EnableGrenadeTouchDamage(scr_entref_t);
void GScr_DisableGrenadeTouchDamage(scr_entref_t);
void GScr_EnableAimAssist(scr_entref_t);
void GScr_DisableAimAssist(scr_entref_t);
void GScr_IsInSecondChance(scr_entref_t);
void GScr_StartTanning(scr_entref_t);
void GScr_StopBurning(scr_entref_t);
void GScr_DepthOfPlayerInWater(scr_entref_t);
void GScr_VisionSetLerpRatio(scr_entref_t);
void GScr_StartPoisoning(scr_entref_t);
void GScr_StopPoisoning(scr_entref_t);
void GScr_StartBinocs(scr_entref_t);
void GScr_StopBinocs(scr_entref_t);
void GScr_IsFlared(scr_entref_t);
void GScr_IsPoisoned(scr_entref_t);
void GScr_StopShellShock(scr_entref_t);
void GScr_GetEntnum(scr_entref_t);
void GScr_SetPlayerCurrentStreak(scr_entref_t);
void GScr_IsOnLadder(scr_entref_t);
void GScr_IsOnSlide(scr_entref_t);
void GScr_IsMantling(scr_entref_t);
void GScr_StartRagdoll(scr_entref_t);
void GScr_IsRagdoll(scr_entref_t);
void GScr_SetMovingPlatformEnabled(scr_entref_t);
void GScr_SetEntityAnimRate(scr_entref_t);
void GScr_GetEntityAnimRate(scr_entref_t);
void GScr_IsZBarrier(scr_entref_t);

using Method = void (*)(scr_entref_t);
static const Method methods[] = {
	Scr_SetPlayerCollision,
	ScrCmd_GetMoveSpeedScale,
	ScrCmd_GetCentroid,
	GScr_IsMartyrdomGrenade,
	GScr_GetEntityNumber,
	GScr_GetEntityType,
	GScr_EnableGrenadeTouchDamage,
	GScr_DisableGrenadeTouchDamage,
	GScr_EnableAimAssist,
	GScr_DisableAimAssist,
	GScr_IsInSecondChance,
	GScr_StartTanning,
	GScr_StopBurning,
	GScr_DepthOfPlayerInWater,
	GScr_VisionSetLerpRatio,
	GScr_StartPoisoning,
	GScr_StopPoisoning,
	GScr_StartBinocs,
	GScr_StopBinocs,
	GScr_IsFlared,
	GScr_IsPoisoned,
	GScr_StopShellShock,
	GScr_GetEntnum,
	GScr_SetPlayerCurrentStreak,
	GScr_IsOnLadder,
	GScr_IsOnSlide,
	GScr_IsMantling,
	GScr_StartRagdoll,
	GScr_IsRagdoll,
	GScr_SetMovingPlatformEnabled,
	GScr_SetEntityAnimRate,
	GScr_GetEntityAnimRate,
	GScr_IsZBarrier,
};

float g_per_ent_anim_rate[62];
scr_const_t scr_const;
static gclient_t clients[2];
struct State
{
	gentity_t entity;
	gclient_t player;
	scr_entref_t reference;
	int lookup;
	int centroid;
	int vectors;
	vec3_t vector;
	ScriptResult script;
};
static State initial, state, expected;
gentity_t *GetEntity(scr_entref_t ref)
{
	state.reference = ref;
	++state.lookup;
	return &state.entity;
}
gentity_t *GetPlayerEntity(scr_entref_t ref)
{
	state.reference = ref;
	state.lookup += 2;
	if (!state.entity.client)
		Scr_ErrorInternal(SCRIPTINSTANCE_SERVER);
	return &state.entity;
}
void G_EntityCentroid(const gentity_t *ent, vec3_t &v)
{
	state.centroid += ent == &state.entity;
	v = ent->currentOrigin;
}
void Scr_AddVector(scriptInstance_t inst, const vec3_t &v)
{
	state.vectors += 1 + inst;
	state.vector = v;
}
extern "C" MS gentity_t *Entity(scr_entref_t ref) { return GetEntity(ref); }
extern "C" MS gentity_t *Player(scr_entref_t ref) { return GetPlayerEntity(ref); }
extern "C" MS void Centroid(const gentity_t *ent, vec3_t &v) { G_EntityCentroid(ent, v); }
extern "C" MS void AddVector(scriptInstance_t inst, const vec3_t &v) { Scr_AddVector(inst, v); }

extern "C" int CheckScript(unsigned char *image, const unsigned *offsets, const unsigned *rvas)
{
	auto binary = Context(image, offsets);
	auto source = Context(nullptr, offsets);
	scr_const.trigger_damage = 457;
	reinterpret_cast<scr_const_t *>(image + offsets[4])->trigger_damage = scr_const.trigger_damage;
	binary.game->clients = source.game->clients = clients;
	unsigned random = 0x842098;
	auto next = [&]() { return random = random * 1664525u + 1013904223u; };
	for (int seed = 0; seed < 128; ++seed)
	{
		auto &ent = initial.entity;
		ent.client = seed & 1 ? &state.player : nullptr;
		ent.actor = seed & 2 ? reinterpret_cast<actor_t *>(&state) : nullptr;
		ent.vehicle = seed & 4 ? reinterpret_cast<vehicle_t *>(&state) : nullptr;
		ent.r.bmodel = seed & 8;
		ent.classname = seed & 16 ? scr_const.trigger_damage : 156;
		ent.s.eType = seed % 24;
		ent.s.number = next() % 1024;
		ent.s.lerp.pos.trType = seed % 17;
		ent.s.lerp.apos.trType = seed % 11;
		ent.s.lerp.eFlags = next();
		ent.s.lerp.eFlags2 = next();
		ent.flags = next();
		for (float &value : ent.currentOrigin.v)
			value = static_cast<int>(next()) * 0.001f;
		initial.player.moveSpeedScaleMultiplier = seed / 15.0f;
		initial.player.currentStreak = next();
		auto &ps = initial.player.ps;
		ps.eFlags2 = next();
		ps.pm_flags = next();
		ps.waterlevel = next();
		ps.clientNum = seed % 2;
		clients[0].needsRevive = next();
		clients[1].needsRevive = next();
		ps.shellshockIndex = next();
		ps.shellshockTime = next();
		ps.shellshockDuration = next();
		ps.poisoned = next();
		ps.binoculars = next();
		ps.visionSetLerpRatio = seed % 5 == 0 ? __builtin_nanf("") : static_cast<float>(seed % 3 - 1);
		args.count = seed & 1;
		args.integers[0] = seed & 8 ? next() : 0;
		args.numbers[0] = seed % 7 == 0 ? __builtin_nanf("") : (seed % 11 - 3) / 4.0f;
		scr_entref_t ref = {static_cast<unsigned short>(seed), static_cast<unsigned short>(seed % 4), seed};
		for (unsigned i = 0; i < sizeof(methods) / sizeof(methods[0]); ++i)
		{
			Method method = methods[i];
			if (!ent.client && (method == GScr_DepthOfPlayerInWater || method == GScr_SetPlayerCurrentStreak
			                    || method == GScr_IsInSecondChance))
				continue;  // B1007
#ifdef T6_STORE_ZM
			auto *rates = reinterpret_cast<float *>(image + offsets[5]);
			for (int j = 0; j < 62; ++j)
				rates[j] = g_per_ent_anim_rate[j] = (j + 1) / 64.0f;
#endif
			memcpy(&state, &initial, sizeof(state));
			RunScript(binary, method, image + rvas[i], ref);
			state.script = result;
			memcpy(&expected, &state, sizeof(state));
			memcpy(&state, &initial, sizeof(state));
			RunScript(source, method, nullptr, ref);
			state.script = result;
#ifdef T6_STORE_ZM
			if (memcmp(rates, g_per_ent_anim_rate, sizeof(g_per_ent_anim_rate)))
				return 1000 * (i + 1) + seed;
#endif
			if (memcmp(&expected, &state, sizeof(state)))
				return 1000 * (i + 1) + seed;
		}
	}
	return 0;
}
