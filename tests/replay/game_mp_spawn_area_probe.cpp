// Test the live client threshold, vehicles, empty areas and entities beyond the returned list.
// Check preserved point data as well as all nine team weights after each spawn command.
#include "game_mp_script_probe.h"
#include "game_mp/g_spawn_area_store.h"
#include "game_mp/g_spawnsystem_mp_store.h"

void GScr_positionWouldTelefrag();
void GScr_BoundsWouldTelefrag();
void GScr_RecordUsedSpawnPoint();
void GScr_ClearSpawnPoints();
void GScr_ClearSpawnPointsBaseWeight();
void GScr_SetSpawnPointsBaseWeight();

static void (*const methods[])() = {
	GScr_positionWouldTelefrag,
	GScr_BoundsWouldTelefrag,
	GScr_RecordUsedSpawnPoint,
	GScr_ClearSpawnPoints,
	GScr_ClearSpawnPointsBaseWeight,
	GScr_SetSpawnPointsBaseWeight,
};
SpawnSystem_t spawnSystem;
static SpawnSystem_t initial;
static gclient_t player;
static int touches;
struct Trace
{
	int checked;
	vec3_t mins;
	vec3_t maxs;
	int mask;
	vec3_t position;
	float angle;
	float score;
	ScriptResult vm;
};
static Trace trace;

void CM_AreaEntities_r(unsigned node, areaParms_t *area)
{
	trace.checked = node == 1 && !area->count && area->maxcount == 1024 && area->contentmask == 0x2800000 ? 1 : -1;
	trace.mins = *area->mins;
	trace.maxs = *area->maxs;
	for (int i = 0; i < touches; ++i)
		area->list[area->count++] = 21 + i;
}
void SpawnSystem_SetPointsBaseWeight(int mask, vec3_t &position, float angle, float score)
{
	trace.mask = mask;
	trace.position = position;
	trace.angle = angle;
	trace.score = score;
}
extern "C" MS void Area(unsigned node, areaParms_t *area) { CM_AreaEntities_r(node, area); }
extern "C" MS void Weight(int mask, vec3_t &position, float angle, float score)
{
	SpawnSystem_SetPointsBaseWeight(mask, position, angle, score);
}
extern "C" MS void *Fill(void *target, int value, size_t length) { return memset(target, value, length); }

extern "C" int CheckScript(unsigned char *image, const unsigned *offsets, const unsigned *rvas)
{
	auto binary = Context(image, offsets);
	auto source = Context(nullptr, offsets);
	auto *original = reinterpret_cast<SpawnSystem_t *>(image + offsets[4]);
	image[offsets[5]] = 0xC3;  // Skip the Windows TLS stack probe.
	const int counts[] = {0, 1, 4, 15, 200};
	for (int seed = 0; seed < 96; ++seed)
	{
		touches = seed % 5;
		player.ps.pm_type = (seed / 3) % 4 + 8;
		binary.entities[22].client = source.entities[22].client = seed & 1 ? &player : nullptr;
		binary.entities[24].s.eType = source.entities[24].s.eType = seed % 3 ? ET_GENERAL : ET_VEHICLE;
		initial.spawnPointCount = counts[seed % 5];
		initial.spawnPointsArchived = true;
		initial.spawnPointIdShift = seed % 3 ? seed : 0x7FFFFFFF;
		memset(initial.spawnPoints, 0x42, sizeof(initial.spawnPoints));
		args.count = 4;
		args.vector = {{seed * 0.3f, -109.75f, seed * -1.5f}};
		args.numbers[2] = seed * -3.25f;
		args.numbers[3] = 0.125f * seed;
		args.integers[0] = seed % 4 ? seed * 37 : 0;
		args.teams[1] = seed % 9;
		args.entity.entnum = 11;
		args.entity.classnum = seed % 3 == 0;
		for (unsigned i = 0; i < sizeof(methods) / sizeof(methods[0]); ++i)
		{
			memcpy(original, &initial, sizeof(initial));
			memcpy(&spawnSystem, &initial, sizeof(initial));
			trace = {};
			RunScript(binary, methods[i], image + rvas[i]);
			trace.vm = result;
			Trace expected = trace;
			trace = {};
			RunScript(source, methods[i], nullptr);
			trace.vm = result;
			if (memcmp(&trace, &expected, sizeof(trace)) || memcmp(original, &spawnSystem, sizeof(initial)))
				return (i + 1) * 1000 + seed;
		}
	}
	return 0;
}
