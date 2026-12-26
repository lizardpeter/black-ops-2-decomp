// Capture notification order and both arguments of the optional use callback. Distinct entity
// numbers, reference indices and script object ids catch mixing up the three representations.
#include "game_mp_script_probe.h"
#include "game_mp/g_trigger_use_store.h"

void ScrCmd_UseBy(scr_entref_t);
void GScr_SetTeamForTrigger(scr_entref_t);
void GScr_SetExcludeTeamForTrigger(scr_entref_t);

static void (*const methods[])(scr_entref_t) = {
	ScrCmd_UseBy,
	GScr_SetTeamForTrigger,
	GScr_SetExcludeTeamForTrigger,
};
scr_const_t scr_const;
entityHandler_t entityHandlers[3];
static char strings[176];
static gentity_t *entities;
struct State
{
	gentity_t entity;
	int selected;
	int order;
	int object;
	int notified;
	int value;
	int count;
	int use;
	ScriptResult vm;
};
static State state, initial, expected;

gentity_t *GetEntity(scr_entref_t ref)
{
	state.selected = ref.entnum;
	return &state.entity;
}
LocalClientNum_t Com_LocalClients_GetPrimary() { return LOCAL_CLIENT_0; }
unsigned Scr_GetEntityId(scriptInstance_t inst, int number, unsigned type, LocalClientNum_t local)
{
	return 0x1000 + number + (inst + type + local) * 0x10000;
}
unsigned FindEntityId(scriptInstance_t inst, int number, unsigned type, LocalClientNum_t local)
{
	return 0x2000 + number + (inst + type + local) * 0x10000;
}
void Scr_AddObject(scriptInstance_t inst, unsigned id)
{
	state.order = state.order * 10 + 1;
	state.object = id + inst;
}
void Scr_NotifyId(scriptInstance_t inst, LocalClientNum_t, unsigned id, unsigned value, unsigned count)
{
	state.order = state.order * 10 + 2;
	state.notified = id + inst;
	state.value = value;
	state.count = count;
}
static void UseEntity(gentity_t *entity, gentity_t *other, gentity_t *activator)
{
	state.order = state.order * 10 + 3;
	state.use = entity == &state.entity && other == activator ? static_cast<int>(other - entities) : -1;
}
extern "C" MS gentity_t *Entity(scr_entref_t ref) { return GetEntity(ref); }
extern "C" MS unsigned EntityId(scriptInstance_t inst, int number, unsigned type, LocalClientNum_t local)
{
	return Scr_GetEntityId(inst, number, type, local);
}
extern "C" MS unsigned Find(scriptInstance_t inst, int number, unsigned type, LocalClientNum_t local)
{
	return FindEntityId(inst, number, type, local);
}
extern "C" MS void Object(scriptInstance_t inst, unsigned id) { Scr_AddObject(inst, id); }
extern "C" MS void Notify(scriptInstance_t inst, LocalClientNum_t local, unsigned id, unsigned value, unsigned count)
{
	Scr_NotifyId(inst, local, id, value, count);
}
extern "C" MS void Use(gentity_t *entity, gentity_t *other, gentity_t *activator) { UseEntity(entity, other, activator); }
extern "C" MS char *Format(const char *fmt, const char *a, const char *b, const char *c, const char *d, const char *e)
{
	return va(fmt, a, b, c, d, e);
}

extern "C" int CheckScript(unsigned char *image, const unsigned *offsets, const unsigned *rvas)
{
	auto binary = Context(image, offsets);
	auto source = Context(nullptr, offsets);
	scr_const.trigger = 19;
	scr_const.trigger_use = 1;
	scr_const.trigger_use_touch = 2;
	scr_const.trigger_radius = 3;
	scr_const.trigger_box = 4;
	scr_const.trigger_radius_use = 5;
	*reinterpret_cast<scr_const_t *>(image + offsets[4]) = scr_const;
	scrMemTreePub.mt_buffer = strings;
	for (int i = 1; i <= 6; ++i)
		snprintf(strings + 4 + i * 24, 24, "type%d", i);
	*reinterpret_cast<scrMemTreePub_t *>(image + offsets[5]) = scrMemTreePub;
	*reinterpret_cast<LocalClientNum_t *>(image + offsets[6]) = LOCAL_CLIENT_0;
	entityHandlers[2].use = UseEntity;
	auto *handlers = reinterpret_cast<entityHandler_t *>(image + offsets[7]);
	handlers[1].use = nullptr;
	handlers[2].use = reinterpret_cast<decltype(entityHandler_t::use)>(Use);
	const scr_entref_t ref = {9, 0, 17};
	for (int seed = 0; seed < 72; ++seed)
	{
		initial.entity.s.number = 64;
		initial.entity.team = 11;
		initial.entity.handler = 1 + seed % 2;
		initial.entity.classname = 1 + seed % 6;
		initial.entity.trigger.excludeTeam = seed & 1;
		args.count = 1;
		args.entity.entnum = 13;
		args.entity.classnum = seed % 3 == 0;
		args.teams[0] = seed % 10;
		source.entities[13].s.number = binary.entities[13].s.number = seed + 33;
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
