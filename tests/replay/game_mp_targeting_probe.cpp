// Distinguish the handle number, owner's entity number and client index. Vary the optional
// target vector and the manual and automatic fuse paths independently.
#include "game_mp_script_probe.h"

void GScr_ShootTurret(scr_entref_t);
void GScr_MissileSetTarget(scr_entref_t);
void GScr_IsFiringTurret(scr_entref_t);
void GScr_IsTurretLockedOn(scr_entref_t);
void GScr_ResetMissileDetonationTime(scr_entref_t);
void GScr_SetOwner(scr_entref_t);
void GScr_SetTurretOwner(scr_entref_t);

static void (*const methods[])(scr_entref_t) = {
	GScr_ShootTurret,
	GScr_MissileSetTarget,
	GScr_IsFiringTurret,
	GScr_IsTurretLockedOn,
	GScr_ResetMissileDetonationTime,
	GScr_SetOwner,
	GScr_SetTurretOwner,
};
WeaponVariantDef *bg_weaponVariantDefs[256];
static WeaponVariantDef variant;
static WeaponDef def;
static gclient_t clients[18];
static TurretInfo turret;
static gentity_t *entities;
static char strings[72];
scr_const_t scr_const;
struct State
{
	gentity_t entity;
	int selected;
	int changes;
	int shot;
	ScriptResult vm;
};
static State state, initial, expected;

gentity_t *GetEntity(scr_entref_t ref)
{
	state.selected = ref.entnum;
	return &state.entity;
}
void EntHandle::setEnt(gentity_t *ent)
{
	++state.changes;
	number = ent ? static_cast<unsigned short>(ent - entities + 1) : 0;
}
void turret_shoot_internal(gentity_t *entity, gentity_t *owner)
{
	state.shot = entity == &state.entity ? static_cast<int>(owner - entities) + 1 : -1;
}
extern "C" MS gentity_t *Entity(scr_entref_t ref) { return GetEntity(ref); }
extern "C" MS char *Format(const char *format, unsigned long long value)
{
	if (strstr(format, "%s"))
		return va(format, reinterpret_cast<const char *>(value));
	return va(format, static_cast<int>(value));
}
extern "C" MS void Handle(EntHandle *handle, gentity_t *ent) { handle->setEnt(ent); }
extern "C" MS void Shoot(gentity_t *entity, gentity_t *owner) { turret_shoot_internal(entity, owner); }

extern "C" int CheckScript(unsigned char *image, const unsigned *offsets, const unsigned *rvas)
{
	auto binary = Context(image, offsets);
	auto source = Context(nullptr, offsets);
	scr_const.rocket = 1;
	*reinterpret_cast<scr_const_t *>(image + offsets[4]) = scr_const;
	scrMemTreePub.mt_buffer = strings;
	strcpy(strings + 28, "rocket");
	strcpy(strings + 52, "other");
	*reinterpret_cast<scrMemTreePub_t *>(image + offsets[5]) = scrMemTreePub;
	bg_weaponVariantDefs[7] = &variant;
	memcpy(image + offsets[6], bg_weaponVariantDefs, sizeof(bg_weaponVariantDefs));
	level.clients = binary.game->clients = clients;
	source.entities[1].s.number = binary.entities[1].s.number = 73;
	def.fuseTime = 4000;
	def.aiFuseTime = 1750;
	const scr_entref_t ref = {14, 0, 21};
	const int types[] = {ET_PLAYER, ET_ACTOR, ET_MISSILE, ET_TURRET, ET_MISSILE};
	const float delays[] = {-0.25f, 2.137f, 0.0f, __builtin_nanf(""), 4.45f, 0.0095f};
	for (int seed = 0; seed < 420; ++seed)
	{
		level.time = binary.game->time = seed % 7 ? seed * 123 : 0x7FFFFFFF;
		binary.entities[1].client = source.entities[1].client = &clients[seed % 18];
		turret.state = seed % 6 - 1;
		variant.weapDef = seed % 13 ? &def : nullptr;
		def.timedDetonation = seed % 7 != 0;
		auto &entity = initial.entity;
		entity.s.number = 22;
		entity.s.eType = types[seed % 5];
		entity.classname = 1 + (seed & 1);
		entity.pTurretInfo = seed % 4 ? &turret : nullptr;
		entity.ownerNum.number = (seed / 4) % 3 ? (seed / 4) % 3 + 1 : 0;
		entity.missileTargetEnt.number = 16;
		entity.missile.targetOffset = {{9, 3, 8}};
		entity.s.lerp.teamAndOwnerIndex = seed * 139;
		entity.s.weapon.weaponData = seed % 11 ? 0x107 : 0x100;
		entity.nextthink = 762;
		args.count = seed % 4;
		args.entity.entnum = 1;
		args.entity.classnum = seed % 9 == 0;
		args.vector = {{0.5f, -5.25f, 9.0f}};
		args.numbers[0] = delays[(seed / 5) % 6];
		binary.vm->stack[0].type = source.vm->stack[0].type = seed % 3 ? VAR_POINTER : VAR_UNDEFINED;
		for (unsigned i = 0; i < sizeof(methods) / sizeof(methods[0]); ++i)
		{
			entities = binary.entities;
			memcpy(&state, &initial, sizeof(state));
			RunScript(binary, methods[i], image + rvas[i], ref);
			state.vm = result;
			memcpy(&expected, &state, sizeof(state));
			entities = source.entities;
			memcpy(&state, &initial, sizeof(state));
			RunScript(source, methods[i], nullptr, ref);
			state.vm = result;
			if (memcmp(&state, &expected, sizeof(state)))
				return (i + 1) * 1000 + seed;
		}
	}
	return 0;
}
