// Exercise the actual free-list instructions. Only Com_Error and the command producer are intercepted.
#include "sound/snd_playback_store.h"
#include "qcommon/qcommon.h"
#include <cstdarg>
#include <cstring>

#define MS __attribute__((ms_abi))
int g_snd_init, g_snd_magic, g_snd_playbackIdCounter;
SndPlayback *g_snd_playbackFreeList;
unsigned int g_snd_playbacksInUse;

struct State
{
	int *init, *magic, *counter;
	SndPlayback **head;
	unsigned int *count;
};
struct Result
{
	int status, counter, calls, errorCode, errorValue;
	unsigned int count, alias;
	char message[72];
	SndPlayback *head, *playback;
	SndPlayback nodes[2];
	int fade;
	float attenuation;
	SndEntHandle ent;
	const vec3_t *position, *direction;
	bool notify, paused, scripted;
	float pitch, pitchRate, volume, volumeRate;
};
static Result *out;

extern "C" MS void error_hook(errorParm_t code, const char *message, int value)
{
	out->calls = out->calls * 10 + 1;
	out->errorCode = code;
	out->errorValue = value;
	std::strncpy(out->message, message, sizeof(out->message) - 1);
}
void Com_Error(errorParm_t code, const char *message, ...)
{
	va_list args;
	va_start(args, message);
	error_hook(code, message, va_arg(args, int));
	va_end(args);
}
void SND_PlayInternal(unsigned int alias, int fade, float attenuation, SndEntHandle ent, const vec3_t *position,
                      const vec3_t *direction, bool notify, SndPlayback *playback, bool paused, bool scripted,
                      float pitch, float pitchRate, float volume, float volumeRate)
{
	out->calls = out->calls * 10 + 2;
	out->alias = alias;
	out->fade = fade;
	out->attenuation = attenuation;
	out->ent = ent;
	out->position = position;
	out->direction = direction;
	out->notify = notify;
	out->playback = playback;
	out->paused = paused;
	out->scripted = scripted;
	out->pitch = pitch;
	out->pitchRate = pitchRate;
	out->volume = volume;
	out->volumeRate = volumeRate;
}
extern "C" MS void play_hook(unsigned int alias, int fade, float attenuation, SndEntHandle ent, const vec3_t *position,
                             const vec3_t *direction, bool notify, SndPlayback *playback, bool paused, bool scripted,
                             float pitch, float pitchRate, float volume, float volumeRate)
{
	SND_PlayInternal(alias, fade, attenuation, ent, position, direction, notify, playback, paused, scripted,
	                 pitch, pitchRate, volume, volumeRate);
}

using Play = int (MS *)(unsigned int, int, float, SndEntHandle, const vec3_t *, const vec3_t *, bool, bool);
using Bundle = int (MS *)(unsigned int, int, float, SndEntHandle, const vec3_t *, const vec3_t *, bool, bool,
                          float, float, float, float);
extern "C" int compare(State *retail, void *function, int bundle, int flags, unsigned int alias, int counter)
{
	State local{&g_snd_init, &g_snd_magic, &g_snd_playbackIdCounter, &g_snd_playbackFreeList, &g_snd_playbacksInUse};
	Result results[2];
	SndPlayback nodes[2];
	vec3_t pos{}, dir{};
	const vec3_t *position = flags & 16 ? &pos : nullptr;
	const vec3_t *direction = flags & 32 ? &dir : nullptr;
	const bool notify = flags & 64;
	const bool paused = flags & 128;
	const SndEntHandle ent{0x1345007};
	for (int i = 0; i < 2; ++i)
	{
		State &s = i ? local : *retail;
		std::memset(nodes, 0xA5, sizeof(nodes));
		nodes[0].next = flags & 8 ? &nodes[1] : nullptr;
		nodes[1].next = nullptr;
		*s.init = flags & 1;
		*s.magic = flags & 2 ? 0x23459876 : 0x12345678;
		*s.counter = counter;
		*s.head = flags & 4 ? nodes : nullptr;
		*s.count = 13;
		out = &results[i];
		std::memset(out, 0, sizeof(*out));
		if (bundle)
			out->status = i ? SND_PlaybackBundle(alias, -27, 0.75f, ent, position, direction, notify, paused,
			                                    1.375f, 1.5f, 0.3125f, 3.5f)
			                : reinterpret_cast<Bundle>(function)(alias, -27, 0.75f, ent, position, direction, notify, paused,
			                                                     1.375f, 1.5f, 0.3125f, 3.5f);
		else
			out->status = i ? SND_Playback(alias, -27, 0.75f, ent, position, direction, notify, paused)
			                : reinterpret_cast<Play>(function)(alias, -27, 0.75f, ent, position, direction, notify, paused);
		out->head = *s.head;
		out->counter = *s.counter;
		out->count = *s.count;
		std::memcpy(out->nodes, nodes, sizeof(nodes));
	}
	return std::memcmp(&results[0], &results[1], sizeof(Result));
}
