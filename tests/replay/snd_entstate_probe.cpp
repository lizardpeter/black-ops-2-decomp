// Compare the entity index, the whole cache, position results and entity-update notifications.
#include "sound/snd_entstate_store.h"
#include "sound/snd_notify_store.h"
#include "qcommon/qcommon.h"
#include <cstring>

#define MS __attribute__((ms_abi))
extern "C"
{
	unsigned int g_snd_frame;
	SndEntState g_snd_entState[272];
	SndEntState *g_snd_entStateIndex[2048];
}
struct State
{
	unsigned int *frame;
	SndEntState *slots;
	SndEntState **index;
};
static State host = {&g_snd_frame, g_snd_entState, g_snd_entStateIndex};
struct Result
{
	int ret, calls;
	SndNotify notify;
	vec3_t origin, velocity, orientation[3];
};
static Result *out;
static bool allocate;

extern "C" MS void error_hook(errorParm_t code, const char *message)
{
	out->calls = code == ERR_DROP && !std::strcmp(message, "Invalid sound handle") ? 9 : -1;
}
void Com_Error(errorParm_t code, const char *message, ...) { error_hook(code, message); }
extern "C" MS SndNotify *get_hook()
{
	out->calls = out->calls * 10 + 1;
	return allocate ? &out->notify : nullptr;
}
SndNotify *SND_GetNewNotify() { return get_hook(); }
extern "C" MS void push_hook(SndNotify *p) { out->calls = out->calls * 10 + (p == &out->notify ? 2 : 3); }
void SND_NotifyPush(SndNotify *p) { push_hook(p); }

static int slot(const State &s, SndEntState *p)
{
	return p ? static_cast<int>(p - s.slots) : -1;
}

extern "C" int compare_entity(State *original, void *entry, int action, unsigned int handle, int depth, int flags)
{
	const unsigned int index = handle & 0xFFF;
	const SndEntHandle ent = {handle};
	Result results[2] = {};
	allocate = (flags & 1) != 0;
	for (int side = 0; side < 2; ++side)
	{
		State &s = side ? host : *original;
		out = &results[side];
		*s.frame = 43;
		std::memset(s.slots, 0, sizeof(g_snd_entState));
		SndEntState *head = nullptr;
		for (int i = depth; i > 0; --i)
		{
			SndEntState &state = s.slots[i - 1];
			state.handle.handle = i == depth && (flags & 2) ? handle : (index | ((i + 35) << 12));
			state.lastUsed = 42;
			state.hasPosition = flags & 4;
			state.next = head;
			state.origin[1] = 2.5f;
			state.velocity[0] = -4.5f;
			state.orientation[2][2] = 0.75f;
			head = &state;
		}
		if (index < 2048)
			s.index[index] = head;
		out->origin[0] = 11.0f;
		out->velocity[1] = 26.0f;
		out->orientation[1][0] = 17.0f;
		if (action == 0)
		{
			auto find = reinterpret_cast<SndEntState *(MS *)(SndEntHandle, bool)>(entry);
			out->ret = slot(s, side ? SND_FindEntState(ent, allocate) : find(ent, allocate));
		}
		else if (action == 1)
		{
			auto get = reinterpret_cast<bool (MS *)(SndEntHandle, vec3_t &, vec3_t &, vec3_t *)>(entry);
			out->ret = side ? SND_GetEntPosition(ent, out->origin, out->velocity, out->orientation)
			                : get(ent, out->origin, out->velocity, out->orientation);
		}
		else
		{
			auto set = reinterpret_cast<void (MS *)(SndEntHandle, const vec3_t &, const vec3_t &, const vec3_t *)>(entry);
			if (side)
				SNDL_SetEntState(ent, out->origin, out->velocity, out->orientation);
			else
				set(ent, out->origin, out->velocity, out->orientation);
		}
	}
	if (index < 2048 && slot(host, host.index[index]) != slot(*original, original->index[index]))
		return 1;
	for (int i = 0; i < 272; ++i)
	{
		const SndEntState &a = original->slots[i], &b = host.slots[i];
		if (std::memcmp(&a, &b, __builtin_offsetof(SndEntState, next)) || slot(*original, a.next) != slot(host, b.next))
			return 2;
	}
	return std::memcmp(results, results + 1, sizeof(Result));
}
