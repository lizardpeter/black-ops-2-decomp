// Replay the Store entry points, logging the ordered calls, the position by value and the aliasing of explicit origins.
#include "cgame/cg_sound_store.h"
#include <cstring>

#define MS __attribute__((ms_abi))
#ifdef T6_STORE_SP
using Entity = centity_sp_t;
centity_sp_t *cg_entitiesArray_sp[1];
#else
using Entity = centity_t;
centity_t *cg_entitiesArray[1];
#endif
GfxWorld *store_world;

static struct Trace
{
	unsigned int calls;
	int client, entity, fade, result;
	unsigned int alias, handle;
	float volume;
	vec3_t origin;
	bool supplied, direction, notify, playback, paused, scriptValues;
	float pitch, pitchRate, attenuation, attenuationRate;
} trace;
static const vec3_t *given;
static bool dedicated;

bool Com_IsDedicatedServer()
{
	trace.calls = 10 * trace.calls + 1;
	return dedicated;
}
void Com_Error(errorParm_t code, const char *, ...)
{
	trace.calls = 10 * trace.calls + 2 + static_cast<unsigned int>(code);
}
SndEntHandle CG_SndEntHandle(LocalClientNum_t client, int entity)
{
	trace.calls = 10 * trace.calls + 4;
	trace.client = client;
	trace.entity = entity;
	return {0x1ABC000u | static_cast<unsigned int>(entity)};
}
static void sound(unsigned int id, int fade, float volume, SndEntHandle ent, const vec3_t *origin, bool paused)
{
	trace.alias = id;
	trace.fade = fade;
	trace.volume = volume;
	trace.handle = ent.handle;
	trace.origin = *origin;
	trace.supplied = origin == given;
	trace.paused = paused;
}
void SND_PlayInternal(unsigned int id, int fade, float volume, SndEntHandle ent, const vec3_t *origin,
                      const vec3_t *direction, bool notify, SndPlayback *playback, bool paused, bool scriptValues,
                      float pitch, float pitchRate, float attenuation, float attenuationRate)
{
	trace.calls = 10 * trace.calls + 5;
	sound(id, fade, volume, ent, origin, paused);
	trace.direction = direction != nullptr;
	trace.notify = notify;
	trace.playback = playback != nullptr;
	trace.scriptValues = scriptValues;
	trace.pitch = pitch;
	trace.pitchRate = pitchRate;
	trace.attenuation = attenuation;
	trace.attenuationRate = attenuationRate;
}
int SND_Playback(unsigned int id, int fade, float volume, SndEntHandle ent, const vec3_t *origin, const vec3_t *, bool, bool paused)
{
	trace.calls = 10 * trace.calls + 6;
	sound(id, fade, volume, ent, origin, paused);
	return 0x65342310;
}

extern "C" MS bool dedicated_hook() { return Com_IsDedicatedServer(); }
extern "C" MS void error_hook(errorParm_t code, const char *message) { Com_Error(code, message); }
extern "C" MS SndEntHandle handle_hook(LocalClientNum_t client, int entity) { return CG_SndEntHandle(client, entity); }
extern "C" MS void play_hook(unsigned int id, int fade, float volume, SndEntHandle ent, const vec3_t *origin,
                             const vec3_t *direction, bool notify, SndPlayback *playback, bool paused, bool scriptValues,
                             float pitch, float pitchRate, float attenuation, float attenuationRate)
{
	SND_PlayInternal(id, fade, volume, ent, origin, direction, notify, playback, paused, scriptValues, pitch, pitchRate,
	                 attenuation, attenuationRate);
}
// Direction and notify are dead arguments in the retail SND_Playback. CG_PlaySoundWithHandle leaves both slots unset.
extern "C" MS int playback_hook(unsigned int id, int fade, float volume, SndEntHandle ent, const vec3_t *origin,
                                unsigned long long, unsigned long long, bool paused)
{
	return SND_Playback(id, fade, volume, ent, origin, nullptr, false, paused);
}

extern "C" void setup(Entity **entities, GfxWorld **world)
{
	static Entity pool[1024];
	static GfxWorld level;
	static GfxBrushModel brushes[4];
#ifdef T6_STORE_SP
	cg_entitiesArray_sp[0] = pool;
#else
	cg_entitiesArray[0] = pool;
#endif
	*entities = pool;
	*world = store_world = &level;
	level.models = brushes;
}

extern "C" int compare(void *retail, int withHandle, int entity, int solid, int model, int flags, unsigned int id,
                       int fade, float volume, const float *values)
{
#ifdef T6_STORE_SP
	Entity &cent = cg_entitiesArray_sp[0][entity];
	auto &state = cent;
#else
	Entity &cent = cg_entitiesArray[0][entity];
	auto &state = cent.nextState;
#endif
	state.solid = solid;
	state.index = model;
	std::memcpy(&cent.poseOrigin, values, 12);
	std::memcpy(store_world->models[model].bounds, values + 3, 24);
	vec3_t input;
	std::memcpy(&input, values + 9, 12);
	given = (flags & 1) ? &input : nullptr;
	dedicated = flags & 2;
	const bool notify = flags & 4;
	using Play = void (MS *)(LocalClientNum_t, int, const vec3_t *, int, bool, float, unsigned int);
	using Playback = int (MS *)(LocalClientNum_t, int, const vec3_t *, int, bool, float, unsigned int);
	std::memset(&trace, 0, sizeof(trace));
	if (withHandle)
		trace.result = reinterpret_cast<Playback>(retail)(LOCAL_CLIENT_0, entity, given, fade, notify, volume, id);
	else
		reinterpret_cast<Play>(retail)(LOCAL_CLIENT_0, entity, given, fade, notify, volume, id);
	Trace expected;
	std::memcpy(&expected, &trace, sizeof(trace));
	std::memset(&trace, 0, sizeof(trace));
	if (withHandle)
		trace.result = CG_PlaySoundWithHandle(LOCAL_CLIENT_0, entity, given, fade, notify, volume, id);
	else
		CG_PlaySound(LOCAL_CLIENT_0, entity, given, fade, notify, volume, id);
	return std::memcmp(&expected, &trace, sizeof(trace));
}
