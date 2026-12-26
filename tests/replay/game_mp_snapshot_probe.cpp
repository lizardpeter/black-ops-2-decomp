// Script list helpers model the VM consuming each pushed value, including undefined slots.
// Vary the maximum client count separately from the input array length and expiry time.
#include "game_mp_script_probe.h"
#include "server/server.h"
#include "universal/dvar.h"

void Scr_GetPlayers();
void Scr_CountPlayers();
void Scr_GetEntByNum();
void GScr_GetDroppedWeapons();
void Scr_GetSnapshotIndexArray();
void Scr_SnapshotAcknowledged();

static void (*const methods[])() = {
	Scr_GetPlayers,
	Scr_CountPlayers,
	Scr_GetEntByNum,
	GScr_GetDroppedWeapons,
	Scr_GetSnapshotIndexArray,
	Scr_SnapshotAcknowledged,
};
serverStatic_t svs;
scr_const_t scr_const;
scrVarGlob_t gScrVarGlob[SCRIPT_INSTANCE_MAX];
static client_t clients[18];
static gclient_t players[18];
static ObjectVariableValue objects[4];
static ChildVariableValue children[24];
static dvar_t maximum;
const dvar_t *com_maxclients = &maximum;
static ScriptContext active;
static int pointerType;
struct Trace
{
	int created;
	unsigned count;
	unsigned ids;
	unsigned entityIds[32];
	VariableValue values[32];
	unsigned lookups;
	unsigned names[24];
	unsigned pending;
};
static Trace trace;

int Dvar_GetInt(const dvar_t *dvar) { return dvar->current.integer; }
LocalClientNum_t Com_LocalClients_GetPrimary() { return LOCAL_CLIENT_0; }
unsigned Scr_GetEntityId(scriptInstance_t inst, int entnum, unsigned type, LocalClientNum_t client)
{
	unsigned id = 0x1000 + entnum + 0x10000 * (type + client + inst);
	trace.entityIds[trace.ids++] = id;
	return id;
}
void Scr_AddObject(scriptInstance_t inst, unsigned id) { trace.pending = id + inst; }
void Scr_MakeArray(scriptInstance_t inst) { trace.created = 1 + inst; }
void Scr_AddArray(scriptInstance_t inst)
{
	auto &vm = active.vm[inst];
	auto &slot = trace.values[trace.count++];
	if (trace.pending)
	{
		slot.type = VAR_POINTER;
		slot.u.intValue = trace.pending;
		trace.pending = 0;
	}
	else
	{
		slot = *vm.top--;
		--vm.inparamcount;
	}
}
int Scr_GetPointerType(scriptInstance_t inst, unsigned index)
{
	ReadArgument(inst, index, 1);
	return pointerType;
}
const char *Scr_GetTypeName(scriptInstance_t inst, unsigned index)
{
	ReadArgument(inst, index, 2);
	return "entity";
}
unsigned Scr_GetObject(scriptInstance_t inst, unsigned index)
{
	ReadArgument(inst, index, 3);
	return 3;
}
unsigned GetVariable(scriptInstance_t inst, unsigned parent, unsigned name)
{
	trace.names[trace.lookups++] = name + (inst + parent) * 0x1000000;
	return (name & 0xFFFF) + 1;
}

extern "C" MS char *Format(const char *fmt, const char *arg) { return va(fmt, arg); }
extern "C" MS void Start(scriptInstance_t inst) { Scr_MakeArray(inst); }
extern "C" MS void Append(scriptInstance_t inst) { Scr_AddArray(inst); }
extern "C" MS void Object(scriptInstance_t inst, unsigned id) { Scr_AddObject(inst, id); }
extern "C" MS unsigned EntityId(scriptInstance_t inst, int n, unsigned type, LocalClientNum_t client)
{
	return Scr_GetEntityId(inst, n, type, client);
}
extern "C" MS int PointerType(scriptInstance_t inst, unsigned i) { return Scr_GetPointerType(inst, i); }
extern "C" MS const char *TypeName(scriptInstance_t inst, unsigned i) { return Scr_GetTypeName(inst, i); }
extern "C" MS unsigned GetObject(scriptInstance_t inst, unsigned i) { return Scr_GetObject(inst, i); }
extern "C" MS unsigned Lookup(scriptInstance_t inst, unsigned parent, unsigned key)
{
	return GetVariable(inst, parent, key);
}

extern "C" int CheckScript(unsigned char *image, const unsigned *offsets, const unsigned *rvas)
{
	auto binary = Context(image, offsets);
	auto source = Context(nullptr, offsets);
	maximum.type = DVAR_TYPE_INT;
	*reinterpret_cast<const dvar_t **>(image + offsets[4]) = com_maxclients;
	scr_const.all = 37;
	*reinterpret_cast<scr_const_t *>(image + offsets[5]) = scr_const;
	*reinterpret_cast<LocalClientNum_t *>(image + offsets[6]) = LOCAL_CLIENT_0;
	reinterpret_cast<serverStatic_t *>(image + offsets[7])->clients = svs.clients = clients;
	gScrVarGlob[0].objectVariableValue = objects;
	gScrVarGlob[0].childVariableValue = children;
	*reinterpret_cast<scrVarGlob_t *>(image + offsets[8]) = gScrVarGlob[0];
	unsigned random = 743;
	auto next = [&]() { return random = random * 1664525u + 1013904223u; };
	for (int i = 0; i < MAX_GENTITIES; ++i)
	{
		g_entities[i].s.number = (i + 7) % MAX_GENTITIES;
		g_entities[i].r.inuse = i % 3 != 1;
		binary.entities[i] = g_entities[i];
	}
	const int numbers[] = {0, -1, 1, 7, 1023, 1024, 500};
	for (int seed = 0; seed < 256; ++seed)
	{
		maximum.current.integer = seed % 19;
		level.time = seed == 18 ? 0x7FFFFFFF : 500;
		args.count = seed % 5 != 0;
		args.integers[0] = numbers[seed % 7];
		args.strings[0] = seed % 3 ? 17 : scr_const.all;
		args.teams[0] = seed % 5;
		for (auto &handle : level.droppedWeaponCue)
			handle.number = next() % 4 ? 1 + next() % MAX_GENTITIES : 0;
		*binary.game = level;
		pointerType = seed % 11 ? VAR_ARRAY : VAR_ENTITY;
		objects[3].u.f.next = seed % 21;
		for (int i = 0; i < 20; ++i)
		{
			auto &entry = children[i + 1];
			entry.type = next() % 3 ? VAR_INTEGER : VAR_UNDEFINED;
			entry.u.value = i < 18 ? next() : 499 + seed % 3;
			if (i >= 18)
				continue;
			players[i].connected = next() % 3;
			players[i].team = next() % 5;
			binary.entities[i].client = g_entities[i].client = next() % 4 ? &players[i] : nullptr;
			clients[i].header.state = next() % 3 ? 5 : 2;
			clients[i].header.netchan.outgoingSequence = i ? next() : 0x7FFFFFFF;
			clients[i].messageAcknowledge = entry.u.value + seed % 3 - 1;
		}
		for (unsigned i = 0; i < sizeof(methods) / sizeof(methods[0]); ++i)
		{
			active = binary;
			trace = {};
			RunScript(binary, methods[i], image + rvas[i]);
			Trace expected = trace;
			ScriptResult vm = result;
			active = source;
			trace = {};
			RunScript(source, methods[i], nullptr);
			if (memcmp(&expected, &trace, sizeof(trace)) || memcmp(&vm, &result, sizeof(result)))
				return (i + 1) * 1000 + seed;
		}
	}
	return 0;
}
