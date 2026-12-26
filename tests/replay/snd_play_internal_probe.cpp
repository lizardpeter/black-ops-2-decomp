// Capture the whole play command, including untouched entity-state bytes, and the order of the guards and calls.
#include "cgame/cg_sound_spatial_store.h"
#include "client/client.h"
#include <cstring>

#define MS __attribute__((ms_abi))
int g_snd_init;
clientUIActive_t clientUIActives[1];
#ifdef T6_STORE_SP
using Entity = centity_sp_t;
centity_sp_t *cg_entitiesArray_sp[1];
bitarray<512> cg_fakeEntitiesInuseBitArray_sp[1];
#else
using Entity = centity_t;
centity_t *cg_entitiesArray[1];
#endif

struct State
{
	int *init, *clientFlags;
	Entity **entities;
	void *bits;
};
struct Result
{
	unsigned int calls;
	SndCommand command;
};
static Result *out;
static bool giveCommand, inUse;
static SndEntHandle handle;

extern "C" MS void error_hook(errorParm_t code, const char *message)
{
	out->calls = out->calls * 10 + (code == ERR_DROP && !std::strcmp(message, "Invalid sound handle") ? 1 : 9);
}
void Com_Error(errorParm_t code, const char *message, ...) { error_hook(code, message); }
bool Com_IsDedicatedServer()
{
	out->calls = out->calls * 10 + 2;
	return false;
}
SndCommand *SND_GetNewCommand()
{
	out->calls = out->calls * 10 + 3;
	return giveCommand ? &out->command : nullptr;
}
bool CG_SoundEntInUse(SndEntHandle ent)
{
	out->calls = out->calls * 10 + (ent.handle == handle.handle ? 4 : 9);
	return inUse;
}
void CG_GetSoundEntityOrientation(SndEntHandle ent, vec3_t *origin, vec3_t *const axis, vec3_t *velocity)
{
	out->calls = out->calls * 10 + (ent.handle == handle.handle ? 5 : 9);
	for (int i = 0; i < 3; ++i)
	{
		(*origin)[i] = i + 5.75f;
		(*velocity)[i] = i - 1.25f;
		for (int j = 0; j < 3; ++j)
			axis[i][j] = 3 * i + j + 1;
	}
}
void SND_CommandPush(SndCommand *cmd)
{
	out->calls = out->calls * 10 + (cmd == &out->command ? 6 : 9);
}

extern "C" MS bool dedicated_hook() { return Com_IsDedicatedServer(); }
extern "C" MS SndCommand *get_hook() { return SND_GetNewCommand(); }
extern "C" MS bool inuse_hook(SndEntHandle ent) { return CG_SoundEntInUse(ent); }
extern "C" MS void orientation_hook(SndEntHandle ent, vec3_t *origin, vec3_t *axis, vec3_t *velocity)
{
	CG_GetSoundEntityOrientation(ent, origin, axis, velocity);
}
extern "C" MS void push_hook(SndCommand *cmd) { SND_CommandPush(cmd); }

using Play = void (MS *)(unsigned int, int, float, SndEntHandle, const vec3_t *, const vec3_t *, bool, SndPlayback *,
                         bool, bool, float, float, float, float);
extern "C" int compare(State *s, Play retail, unsigned int id, int index, int flags, int options)
{
	static Entity pool[MAX_LOCAL_CENTITIES];
	handle.handle = 0x013005000u | index | (options & 1 ? 0x80000 : 0);
	*s->init = g_snd_init = flags & 1;
	giveCommand = flags & 2;
	*s->clientFlags = clientUIActives[0].flags = flags & 4 ? 0x21 : 0x11;
	inUse = flags & 8;
	const short useCount = flags & 16 ? 0x25 : 0x24;
#ifdef T6_STORE_SP
	*s->entities = cg_entitiesArray_sp[0] = pool;
	auto &bits = cg_fakeEntitiesInuseBitArray_sp[0];
	bits = {};
	if (inUse && index >= MAX_GENTITIES && index < MAX_GENTITIES + 512)
		bits.setBit(index - MAX_GENTITIES);
	std::memcpy(s->bits, &bits, sizeof(bits));
	if (index < MAX_GENTITIES + 512)
	{
		pool[index].packed_bits[1] = flags & 32 ? 1 : 0;
		pool[index].useCount = useCount;
	}
#else
	*s->entities = cg_entitiesArray[0] = pool;
	if (index < MAX_LOCAL_CENTITIES)
		pool[index].nextState.lerp.useCount = useCount;
#endif
	vec3_t pos{}, dir{};
	for (int i = 0; i < 3; ++i)
	{
		pos[i] = i * 2.5f;
		dir[i] = -3.75f + i;
	}
	SndPlayback p{};
	const vec3_t *position = options & 2 ? &pos : nullptr;
	const vec3_t *direction = options & 4 ? &dir : nullptr;
	const bool notify = options & 8;
	SndPlayback *playback = options & 16 ? &p : nullptr;
	const bool paused = options & 32;
	const bool script = options & 64;
	Result a, b;
	std::memset(&a, 0xA5, sizeof(a));
	std::memset(&b, 0xA5, sizeof(b));
	a.calls = b.calls = 0;
	out = &a;
	retail(id, -13, 0.375f, handle, position, direction, notify, playback, paused, script, 3.25f, 0.5f, -1.25f, 0.0625f);
	out = &b;
	SND_PlayInternal(id, -13, 0.375f, handle, position, direction, notify, playback, paused, script,
	                 3.25f, 0.5f, -1.25f, 0.0625f);
	return std::memcmp(&a, &b, sizeof(a));
}
