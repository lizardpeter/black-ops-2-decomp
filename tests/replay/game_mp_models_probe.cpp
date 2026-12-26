// Leave the model name lookup and entity walk intact. Compare all changed ground references,
// trajectories, model and vehicle fields as well as the external effects in order.
#include "game_mp_script_probe.h"
#include "game_mp/g_dobj_store.h"
#include "server/server.h"

void ScrCmd_SetModel(scr_entref_t);
void ScrCmd_SetEnemyModel(scr_entref_t);
void ScrCmd_MakeUsable(scr_entref_t);
void ScrCmd_Hide(scr_entref_t);
void GScr_RestoreDefaultDropPitch(scr_entref_t);

static void (*const methods[])(scr_entref_t) = {
	ScrCmd_SetModel,
	ScrCmd_SetEnemyModel,
	ScrCmd_MakeUsable,
	ScrCmd_Hide,
	GScr_RestoreDefaultDropPitch,
};
scr_const_t scr_const;
server_t sv;
extern "C" { unsigned char objBuf[16 * 0x90]; }
short serverObjMap[MAX_GENTITIES];
static char strings[64];
static TurretInfo turret;
static const DObj *expectedObj;
static int bone;
struct State
{
	gentity_t entity;
	gclient_t client;
	vehicle_t vehicle;
	unsigned calls;
	int selected;
	int model;
	int contents;
	int lastTag;
	ScriptResult vm;
};
static State state, expected, initial;
static gentity_t ground[24];

gentity_t *GetEntity(scr_entref_t ref)
{
	state.selected = ref.entnum;
	return &state.entity;
}
unsigned SL_FindLowercaseString(const char *name)
{
	state.calls = state.calls * 10 + (name == strings + 28 ? 1 : 0);
	return 7;
}
void G_DObjUpdate(gentity_t *entity)
{
	state.calls = state.calls * 10 + 2;
	state.model = entity->model;
}
int DObjGetContents(const DObj *obj)
{
	state.calls = state.calls * 10 + (obj == expectedObj ? 3 : 0);
	return 0x120;
}
void DObjCalcBounds(DObj *obj, vec3_t &mins, vec3_t &maxs)
{
	state.calls = state.calls * 10 + (obj == expectedObj ? 4 : 0);
	mins = {{-2, -5, -12}};
	maxs = {{4, 5, 10}};
}
void SV_LinkEntity(gentity_t *entity)
{
	state.calls = state.calls * 10 + 5;
	state.contents = entity->contents;
}
void G_HideVehicle(gentity_t *entity)
{
	state.calls = state.calls * 10 + (entity == &state.entity ? 6 : 0);
}
int SV_DObjGetBoneIndex(const gentity_t *entity, unsigned tag)
{
	state.calls = state.calls * 10 + (entity == &state.entity ? 7 : 0);
	state.lastTag = tag;
	return bone;
}
void turret_RestoreDefaultDropPitch(gentity_t *entity)
{
	state.calls = state.calls * 10 + (entity == &state.entity ? 8 : 0);
}

extern "C" MS gentity_t *Entity(scr_entref_t ref) { return GetEntity(ref); }
extern "C" MS unsigned Lookup(const char *name) { return SL_FindLowercaseString(name); }
extern "C" MS void Update(gentity_t *entity) { G_DObjUpdate(entity); }
extern "C" MS int Contents(const DObj *obj) { return DObjGetContents(obj); }
extern "C" MS void Bounds(DObj *obj, vec3_t &mins, vec3_t &maxs) { DObjCalcBounds(obj, mins, maxs); }
extern "C" MS void Link(gentity_t *entity) { SV_LinkEntity(entity); }
extern "C" MS void Hide(gentity_t *entity) { G_HideVehicle(entity); }
extern "C" MS int Bone(const gentity_t *entity, unsigned tag) { return SV_DObjGetBoneIndex(entity, tag); }
extern "C" MS void Pitch(gentity_t *entity) { turret_RestoreDefaultDropPitch(entity); }

extern "C" int CheckScript(unsigned char *image, const unsigned *offsets, const unsigned *rvas)
{
	auto binary = Context(image, offsets);
	auto source = Context(nullptr, offsets);
	scr_const._ = 99;
	scr_const.tag_origin = 57;
	*reinterpret_cast<scr_const_t *>(image + offsets[5]) = scr_const;
	auto &server = *reinterpret_cast<server_t *>(image + offsets[6]);
	sv.configstrings[0x436 + 4] = server.configstrings[0x436 + 4] = 7;
	scrMemTreePub.mt_buffer = strings;
	strcpy(strings + 28, "test_model");
	*reinterpret_cast<scrMemTreePub_t *>(image + offsets[7]) = scrMemTreePub;
	unsigned random = 0x1D4E;
	auto next = [&]() { return random = random * 1664525u + 1013904223u; };
	const int types[] = {ET_GENERAL, ET_SCRIPTMOVER, ET_VEHICLE, ET_PLANE, ET_MISSILE};
	const scr_entref_t ref = {27, 0, 412};
	for (int seed = 0; seed < 300; ++seed)
	{
		level.time = binary.game->time = next();
		level.num_entities = binary.game->num_entities = seed % 25;
		auto &entity = initial.entity;
		entity.s.number = seed % 17 ? 27 : ENTITYNUM_WORLD;
		entity.s.eType = types[seed % 5];
		entity.s.enemyModel = 101;
		entity.model = 17;
		entity.client = seed & 1 ? &state.client : nullptr;
		entity.vehicle = &state.vehicle;
		entity.pTurretInfo = seed % 3 ? &turret : nullptr;
		entity.s.lerp.eFlags = next();
		entity.s.clientMask[0] = next();
		entity.contents = next();
		entity.spawnflags = next();
		entity.flags = next();
		initial.client.ps.eFlags = next();
		bone = seed % 6 - 1;
		for (int i = 0; i < 5; ++i)
			initial.vehicle.entryPoints[i] = seed % 8 == i ? seed : -1;
		initial.vehicle.seats[0] = seed % 4 ? -1 : 28;
		int handle = seed % 3 ? 7 : 0;
		serverObjMap[entity.s.number] = reinterpret_cast<short *>(image + offsets[4])[entity.s.number] = handle;
		for (auto &other : ground)
		{
			other.r.inuse = next() % 4 != 0;
			other.s.groundEntityNum = next() % 3 ? entity.s.number : 3;
			other.s.eType = types[next() % 5];
			other.s.lerp.pos.trType = next() % 3 ? 0 : 1;
			other.s.lerp.pos.trTime = next();
			other.s.lerp.pos.trDuration = next();
			other.s.lerp.pos.trDelta = {{4, 5, 6}};
			other.currentOrigin = {{32, -15, seed * 0.5f}};
		}
		args.count = seed % 3;
		args.strings[0] = 1 + (seed & 1);
		args.teams[0] = seed % 4;
		for (unsigned i = 0; i < sizeof(methods) / sizeof(methods[0]); ++i)
		{
			memcpy(binary.entities, ground, sizeof(ground));
			memcpy(&state, &initial, sizeof(state));
			expectedObj = reinterpret_cast<DObj *>(image + offsets[8] + handle * 0x90);
			RunScript(binary, methods[i], image + rvas[i], ref);
			state.vm = result;
			memcpy(&expected, &state, sizeof(state));
			memcpy(source.entities, ground, sizeof(ground));
			memcpy(&state, &initial, sizeof(state));
			expectedObj = reinterpret_cast<DObj *>(objBuf + handle * 0x90);
			RunScript(source, methods[i], nullptr, ref);
			state.vm = result;
			if (memcmp(&state, &expected, sizeof(state)) || memcmp(binary.entities, source.entities, sizeof(ground)))
				return (i + 1) * 1000 + seed;
		}
	}
	return 0;
}
