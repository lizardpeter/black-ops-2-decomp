// The arc query returns a script array. Record the key sequence while leaving the VM values for comparison.
#include "game_mp_script_probe.h"

void GScr_SetTurretCarried(scr_entref_t);
void GScr_SetTurretMinimapVisible(scr_entref_t);
void GScr_StartFiring(scr_entref_t);
void GScr_StopFiring(scr_entref_t);
void GScr_StopShootTurret(scr_entref_t);
void GScr_GetTurretOwner(scr_entref_t);
void GScr_SetTargetEntity(scr_entref_t);
void GScr_GetTurretArcLimits(scr_entref_t);
void GScr_SetAiSpread(scr_entref_t);
void GScr_SetPlayerSpread(scr_entref_t);
void GScr_SetSuppressionTime(scr_entref_t);
void GScr_ClearTargetEntity(scr_entref_t);
void GScr_SetTurretTeam(scr_entref_t);
void GScr_SetTurretIgnoreGoals(scr_entref_t);
void GScr_MakeTurretUsable(scr_entref_t);
void GScr_MakeTurretUnusable(scr_entref_t);
void GScr_GetTurretTarget(scr_entref_t);
void GScr_SetDefaultDropPitch(scr_entref_t);
void GScr_SetScanningPitch(scr_entref_t);
void GScr_SetRightArc(scr_entref_t);
void GScr_SetLeftArc(scr_entref_t);
void GScr_SetTopArc(scr_entref_t);
void GScr_SetBottomArc(scr_entref_t);

static void (*const methods[])(scr_entref_t) = {
	GScr_SetTurretCarried,
	GScr_SetTurretMinimapVisible,
	GScr_StartFiring,
	GScr_StopFiring,
	GScr_StopShootTurret,
	GScr_GetTurretOwner,
	GScr_SetTargetEntity,
	GScr_GetTurretArcLimits,
	GScr_SetAiSpread,
	GScr_SetPlayerSpread,
	GScr_SetSuppressionTime,
	GScr_ClearTargetEntity,
	GScr_SetTurretTeam,
	GScr_SetTurretIgnoreGoals,
	GScr_MakeTurretUsable,
	GScr_MakeTurretUnusable,
	GScr_GetTurretTarget,
	GScr_SetDefaultDropPitch,
	GScr_SetScanningPitch,
	GScr_SetRightArc,
	GScr_SetLeftArc,
	GScr_SetTopArc,
	GScr_SetBottomArc,
};

scr_const_t scr_const;
static char strings[48];
static gentity_t *entities;

struct State
{
	gentity_t entity;
	TurretInfo turret;
	scr_entref_t reference;
	unsigned lookups;
	unsigned keys[4];
	int keyCount;
	int arrays;
	unsigned object;
	int changes;
	ScriptResult script;
};
static State initial, state, expected;

gentity_t *GetEntity(scr_entref_t ref)
{
	state.reference = ref;
	++state.lookups;
	return &state.entity;
}
LocalClientNum_t Com_LocalClients_GetPrimary() { return LOCAL_CLIENT_0; }
void Scr_MakeArray(scriptInstance_t inst) { state.arrays += inst + 1; }
void Scr_AddArrayStringIndexed(scriptInstance_t inst, unsigned key)
{
	state.keys[state.keyCount++] = 65536 * inst + key;
}
unsigned Scr_GetEntityId(scriptInstance_t inst, int entnum, unsigned type, LocalClientNum_t client)
{
	return 1 + entnum + (inst << 12) + (type << 16) + (client << 20);
}
void Scr_AddObject(scriptInstance_t inst, unsigned id) { state.object = id + inst; }
void EntHandle::setEnt(gentity_t *ent)
{
	++state.changes;
	number = ent ? static_cast<unsigned short>(ent - entities + 1) : 0;
}
extern "C" MS gentity_t *Entity(scr_entref_t ref) { return GetEntity(ref); }
extern "C" MS char *Format(const char *format, const char *name) { return va(format, name); }
extern "C" MS void MakeArray(scriptInstance_t inst) { Scr_MakeArray(inst); }
extern "C" MS void ArrayKey(scriptInstance_t inst, unsigned key) { Scr_AddArrayStringIndexed(inst, key); }
extern "C" MS unsigned EntityId(scriptInstance_t inst, int entnum, unsigned type, LocalClientNum_t client)
{
	return Scr_GetEntityId(inst, entnum, type, client);
}
extern "C" MS void Object(scriptInstance_t inst, unsigned id) { Scr_AddObject(inst, id); }
extern "C" MS void Handle(EntHandle *handle, gentity_t *ent) { handle->setEnt(ent); }

static void Run(ScriptContext context, unsigned i, unsigned char *original, scr_entref_t ref)
{
	entities = context.entities;
	memcpy(&state, &initial, sizeof(state));
	RunScript(context, methods[i], original, ref);
	state.script = result;
}

extern "C" int CheckScript(unsigned char *image, const unsigned *offsets, const unsigned *rvas)
{
	auto binary = Context(image, offsets);
	auto source = Context(nullptr, offsets);
	scr_const.arc_min_pitch = 201;
	scr_const.arc_max_pitch = 158;
	scr_const.arc_min_yaw = 92;
	scr_const.arc_max_yaw = 33;
	*reinterpret_cast<scr_const_t *>(image + offsets[4]) = scr_const;
	scrMemTreePub.mt_buffer = strings;
	strcpy(strings + 28, "other_class");
	*reinterpret_cast<scrMemTreePub_t *>(image + offsets[5]) = scrMemTreePub;
	*reinterpret_cast<LocalClientNum_t *>(image + offsets[6]) = LOCAL_CLIENT_0;
	for (int i = 0; i < MAX_GENTITIES; ++i)
		source.entities[i].s.number = binary.entities[i].s.number = (i + 12) % MAX_GENTITIES;
	unsigned random = 0x318408;
	auto next = [&]() { return random = random * 1664525u + 1013904223u; };
	for (int seed = 0; seed < 128; ++seed)
	{
		auto &ent = initial.entity;
		ent.classname = 1;
		ent.pTurretInfo = seed % 5 == 0 ? nullptr : &state.turret;
		ent.active = seed & 1;
		ent.ownerNum.number = seed & 2 ? 10 : 0;
		ent.s.lerp.eFlags = next();
		ent.s.lerp.teamAndOwnerIndex = next();
		ent.s.lerp.u.turret.flags = next();
		auto &turret = initial.turret;
		turret.flags = next();
		turret.manualTarget.number = 4;
		turret.target.number = seed & 4 ? 12 : 0;
		for (float &value : turret.arcmin)
			value = static_cast<int>(next()) * 0.001f;
		for (float &value : turret.arcmax)
			value = static_cast<int>(next()) * 0.001f;
		args.count = 1;
		args.integers[0] = seed & 8 ? next() : 0;
		args.teams[0] = next() % 10;
		args.numbers[0] = seed % 7 == 0 ? __builtin_nanf("") : (seed % 9 - 4) * 2.75f;
		args.entity.entnum = 101;
		args.entity.classnum = seed % 3 == 0;
		scr_entref_t ref = {static_cast<unsigned short>(seed * 5), 0, seed};
		for (unsigned i = 0; i < sizeof(methods) / sizeof(methods[0]); ++i)
		{
			Run(binary, i, image + rvas[i], ref);
			memcpy(&expected, &state, sizeof(state));
			Run(source, i, nullptr, ref);
			if (memcmp(&state, &expected, sizeof(state)))
				return 1000 * (i + 1) + seed;
		}
	}
	return 0;
}
