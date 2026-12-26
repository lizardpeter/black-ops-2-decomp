// Vary the barrier, state, rate, model name and the DObj independently.
#include "game_mp_script_probe.h"
#include "game_mp/g_dobj_store.h"

void GScr_SetZBarrierPieceState(scr_entref_t);
void GScr_SetZBarrierColModel(scr_entref_t);

static void (*const methods[])(scr_entref_t) = {
	GScr_SetZBarrierPieceState,
	GScr_SetZBarrierColModel,
};
scr_const_t scr_const;
extern "C" { unsigned char objBuf[16 * 0x90]; }
short serverObjMap[MAX_GENTITIES];
static char strings[64];
static gentity_t *active;
static const DObj *expectedObj;
struct Trace
{
	int index;
	int piece;
	int state;
	float rate;
	int calls;
	int model;
	int contents;
	ScriptResult vm;
};
static Trace trace;
int GScr_GetZBarrierPieceIndex(gentity_t *entity)
{
	trace.index = entity == active ? 1 : -1;
	return args.integers[0];
}
unsigned Scr_GetConstLowercaseString(scriptInstance_t inst, unsigned index)
{
	ReadArgument(inst, index, 8);
	return args.strings[index];
}
void ZBarrier_SetPieceState(gentity_t *entity, int piece, int state, float rate)
{
	trace.piece = entity == active ? piece : -1;
	trace.state = state;
	trace.rate = rate;
}
int G_ModelIndex(const char *name)
{
	trace.calls = name == strings + 28 ? 1 : -1;
	return 123;
}
void G_DObjUpdate(gentity_t *entity)
{
	trace.calls = trace.calls * 10 + 2;
	trace.model = entity->model;
}
int DObjGetContents(const DObj *obj)
{
	trace.calls = trace.calls * 10 + (obj == expectedObj ? 3 : 0);
	return 0x120;
}
void DObjCalcBounds(DObj *obj, vec3_t &mins, vec3_t &maxs)
{
	trace.calls = trace.calls * 10 + (obj == expectedObj ? 4 : 0);
	mins = {{-4, -5, -6}};
	maxs = {{2, 9, 12}};
}
void SV_LinkEntity(gentity_t *entity)
{
	trace.calls = trace.calls * 10 + 5;
	trace.contents = entity->contents;
}
extern "C" MS int Index(gentity_t *entity) { return GScr_GetZBarrierPieceIndex(entity); }
extern "C" MS unsigned Lower(scriptInstance_t inst, unsigned i) { return Scr_GetConstLowercaseString(inst, i); }
extern "C" MS void PieceState(gentity_t *entity, int piece, int state, float rate)
{
	ZBarrier_SetPieceState(entity, piece, state, rate);
}
extern "C" MS char *Format(const char *format, int n) { return va(format, n); }
extern "C" MS int Model(const char *name) { return G_ModelIndex(name); }
extern "C" MS void Update(gentity_t *entity) { G_DObjUpdate(entity); }
extern "C" MS int Contents(const DObj *obj) { return DObjGetContents(obj); }
extern "C" MS void Bounds(DObj *obj, vec3_t &mins, vec3_t &maxs) { DObjCalcBounds(obj, mins, maxs); }
extern "C" MS void Link(gentity_t *entity) { SV_LinkEntity(entity); }

extern "C" int CheckScript(unsigned char *image, const unsigned *offsets, const unsigned *rvas)
{
	auto binary = Context(image, offsets);
	auto source = Context(nullptr, offsets);
	scr_const.open = 10;
	scr_const.closed = 11;
	scr_const.opening = 12;
	scr_const.closing = 13;
	scr_const.targetted_by_zombie = 14;
	*reinterpret_cast<scr_const_t *>(image + offsets[5]) = scr_const;
	scrMemTreePub.mt_buffer = strings;
	strcpy(strings + 28, "barrier");
	*reinterpret_cast<scrMemTreePub_t *>(image + offsets[6]) = scrMemTreePub;
	for (int seed = 0; seed < 180; ++seed)
	{
		scr_entref_t ref = {7, static_cast<unsigned short>(seed % 17 == 0), 45};
		gentity_t entity = {};
		entity.s.number = 15;
		entity.s.eType = seed % 13 ? ET_ZBARRIER : ET_GENERAL;
		entity.model = 31;
		entity.contents = 0xFF34;
		entity.r.svFlags = seed;
		int handle = seed % 5 ? 8 : 0;
		serverObjMap[15] = reinterpret_cast<short *>(image + offsets[4])[15] = handle;
		args.count = 2 + (seed / 6) % 3;
		args.strings[0] = 1 + seed % 2;
		args.strings[1] = 10 + seed % 6;
		args.integers[0] = (seed / 3) % 6;
		args.numbers[2] = seed % 7 ? 0.5f * seed - 18.0f : __builtin_nanf("");
		for (unsigned i = 0; i < sizeof(methods) / sizeof(methods[0]); ++i)
		{
			active = binary.entities + ref.entnum;
			memcpy(active, &entity, sizeof(entity));
			expectedObj = reinterpret_cast<DObj *>(image + offsets[7] + handle * 0x90);
			trace = {};
			RunScript(binary, methods[i], image + rvas[i], ref);
			trace.vm = result;
			Trace expected = trace;
			active = source.entities + ref.entnum;
			memcpy(active, &entity, sizeof(entity));
			expectedObj = reinterpret_cast<DObj *>(objBuf + handle * 0x90);
			trace = {};
			RunScript(source, methods[i], nullptr, ref);
			trace.vm = result;
			if (memcmp(&trace, &expected, sizeof(trace)) || memcmp(active, binary.entities + ref.entnum, sizeof(entity)))
				return (i + 1) * 1000 + seed;
		}
	}
	return 0;
}
