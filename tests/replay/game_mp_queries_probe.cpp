// The original inlines SND_FindAlias. Supply its lower-level lookups for both successful and
// unsuccessful aliases. Vary the VM object type independently of the vehicle pointer.
#include "game_mp_script_probe.h"
#include "sound/snd_bank_store.h"

void GScr_GetBrushModelCenter();
void ScrCmd_SoundExists();
void ScrCmd_SoundGetPlaybackTime();
void GScr_GetWaterHeight();
void GScr_IsVehicle();

static void (*const methods[])() = {
	GScr_GetBrushModelCenter,
	ScrCmd_SoundExists,
	ScrCmd_SoundGetPlaybackTime,
	GScr_GetWaterHeight,
	GScr_IsVehicle,
};
static char strings[80];
static SndAliasList list;
static bool available;
static int playback, init, pointerType;
static unsigned alias;
static vehicle_t vehicle;
static float height;
struct Trace
{
	vec3_t vector;
	int added;
	int playback;
	int water;
	ScriptResult vm;
};
static Trace trace;

SndAliasList *SND_FindAlias(const char *name)
{
	return init && name && *name && alias && available && list.count ? &list : nullptr;
}
int SND_GetPlaybackTime(const char *name)
{
	trace.playback = name ? static_cast<int>(name - strings) : -1;
	return playback;
}
int Scr_GetPointerType(scriptInstance_t inst, unsigned index)
{
	ReadArgument(inst, index, 8);
	return pointerType;
}
float CM_GetWaterHeight(const vec3_t &point, float top, float bottom)
{
	trace.water = !memcmp(&args.vector, &point, sizeof(point)) && top == 200 && bottom == -200 ? 1 : -1;
	return height;
}
void Scr_AddVector(scriptInstance_t inst, const vec3_t &point)
{
	trace.added = 1 + inst;
	trace.vector = point;
}
extern "C" MS unsigned Alias(const char *name) { return name == strings + 28 ? alias : 0; }
extern "C" MS SndAliasList *Lookup(unsigned id) { return id == alias && available ? &list : nullptr; }
extern "C" MS int Playback(const char *name) { return SND_GetPlaybackTime(name); }
extern "C" MS int PointerType(scriptInstance_t inst, unsigned index) { return Scr_GetPointerType(inst, index); }
extern "C" MS float Water(const vec3_t &point, float top, float bottom) { return CM_GetWaterHeight(point, top, bottom); }
extern "C" MS void PushVector(scriptInstance_t inst, const vec3_t &point) { Scr_AddVector(inst, point); }
extern "C" MS char *Format(const char *fmt, int index) { return va(fmt, index); }

extern "C" int CheckScript(unsigned char *image, const unsigned *offsets, const unsigned *rvas)
{
	auto binary = Context(image, offsets);
	auto source = Context(nullptr, offsets);
	scrMemTreePub.mt_buffer = strings;
	strcpy(strings + 28, "test_sound");
	*reinterpret_cast<scrMemTreePub_t *>(image + offsets[4]) = scrMemTreePub;
	for (int seed = 0; seed < 256; ++seed)
	{
		args.count = seed % 11 ? 1 : 0;
		args.strings[0] = seed % 3;
		args.entity.entnum = seed;
		args.entity.classnum = seed % 7 == 0;
		args.vector = {{22.5f, -19.33f, seed * 1.26f}};
		source.vm->stack[0].type = binary.vm->stack[0].type = seed & 1 ? VAR_POINTER : VAR_INTEGER;
		pointerType = seed & 2 ? VAR_ENTITY : VAR_ARRAY;
		gentity_t &entity = g_entities[seed];
		entity.vehicle = seed & 4 ? &vehicle : nullptr;
		entity.absmin = {{-10.0f, seed * -0.5f, 72.0f}};
		entity.absmax = {{27.0f, 183.0f, seed * 1.2f + 73.5f}};
		binary.entities[seed] = entity;
		height = seed % 8 ? seed * 0.125f : __builtin_nanf("");
		playback = seed * 31 - 9;
		init = *reinterpret_cast<int *>(image + offsets[5]) = seed & 1;
		alias = seed & 2 ? 0x80000007 : 0;
		available = seed & 4;
		list.count = (seed >> 3) % 3 - 1;
		for (unsigned i = 0; i < sizeof(methods) / sizeof(methods[0]); ++i)
		{
			trace = {};
			RunScript(binary, methods[i], image + rvas[i]);
			trace.vm = result;
			Trace expected = trace;
			trace = {};
			RunScript(source, methods[i], nullptr);
			trace.vm = result;
			if (memcmp(&trace, &expected, sizeof(trace)))
				return (i + 1) * 1000 + seed;
		}
	}
	return 0;
}
