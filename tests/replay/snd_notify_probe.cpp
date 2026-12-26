// Compare sound-to-game notifications, including generated commands and playback state.
#include "sound/snd_notify_store.h"
#include "sound/snd_entity_store.h"
#include "cgame/cg_sound_subtitle_store.h"
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#define MS __attribute__((ms_abi))
int g_snd_init, g_snd_banksLoading;
SndPlayback *g_snd_playbackFreeList;
unsigned int g_snd_playbacksInUse;
clientUIActive_t clientUIActives[1];
const dvar_t *sv_running;
LocalClientNum_t primaryLocalClient;
#ifdef T6_STORE_SP
using Entity = centity_sp_t;
centity_sp_t *cg_entitiesArray_sp[1];
bitarray<512> cg_fakeEntitiesInuseBitArray_sp[1];
int com_errorEntered;
cg_t *cgArray;
cgs_t *cgsArray;
ClientGameState clientGameStates[MAX_LOCAL_CLIENTS];
const dvar_t *cg_subtitleWidthStandard, *cg_subtitleWidthWidescreen;
#else
using Entity = centity_t;
centity_t *cg_entitiesArray[1];
#endif

struct State
{
	int *init, *flags;
	Entity **entities;
	void *bits;
	LocalClientNum_t *primary;
	const dvar_t **running;
	SndPlayback **head;
	unsigned int *used;
	int *loading;
#ifdef T6_STORE_SP
	int *error;
	cg_t **cg;
	ClientGameState *clients;
	cgs_t **cgs;
	const dvar_t **standard, **wide;
#endif
};
struct Result
{
	unsigned int calls, handle, used;
	int loading, duration, width, client;
	char text[64];
	SndCommand command;
	SndPlayback playback;
	SndPlayback *head;
};
static Result *out;
static unsigned int options;

extern "C" MS bool dedicated_hook() { return false; }
bool Com_IsDedicatedServer() { return false; }
extern "C" MS bool inuse_hook(SndEntHandle ent) { return (options & 4) != 0; }
bool CG_SoundEntInUse(SndEntHandle ent) { return inuse_hook(ent); }
extern "C" MS SndCommand *get_hook()
{
	out->calls = out->calls * 10 + 1;
	return options & 8 ? &out->command : nullptr;
}
SndCommand *SND_GetNewCommand() { return get_hook(); }
extern "C" MS void orientation_hook(SndEntHandle ent, vec3_t *origin, vec3_t *axis, vec3_t *velocity)
{
	out->calls = out->calls * 10 + 2;
	out->handle = ent.handle;
	for (int i = 0; i < 3; ++i)
	{
		(*origin)[i] = 1.5f + i;
		(*velocity)[i] = -3.5f + i;
		for (int j = 0; j < 3; ++j)
			axis[i][j] = 10 * i + j;
	}
}
void CG_GetSoundEntityOrientation(SndEntHandle ent, vec3_t *origin, vec3_t *axis, vec3_t *velocity)
{
	orientation_hook(ent, origin, axis, velocity);
}
extern "C" MS void push_hook(SndCommand *cmd) { out->calls = out->calls * 10 + (cmd == &out->command ? 3 : 9); }
void SND_CommandPush(SndCommand *cmd) { push_hook(cmd); }

#ifdef T6_STORE_SP
extern "C" MS void subtitle_hook(LocalClientNum_t client, const char *text, int duration, int width)
{
	out->client = client;
	out->width = width;
#else
extern "C" MS void subtitle_hook(int duration, const char *text)
{
#endif
	out->calls = out->calls * 10 + 4;
	out->duration = duration;
	std::snprintf(out->text, sizeof(out->text), "%s", text ? text : "(null)");
}
#ifdef T6_STORE_SP
void CL_SubtitlePrint(LocalClientNum_t client, const char *text, int duration, int width)
{
	subtitle_hook(client, text, duration, width);
}
int Dvar_GetInt(const dvar_t *dvar) { return dvar ? dvar->current.integer : 0; }
#else
void CG_SubtitleSndLengthNotify(int duration, const char *text) { subtitle_hook(duration, text); }
#endif
extern "C" MS int atoi_hook(const char *s) { return std::atoi(s); }
bool Dvar_GetBool(const dvar_t *dvar)
{
	return dvar && (dvar->type == DVAR_TYPE_BOOL ? dvar->current.enabled : std::atoi(dvar->current.string) != 0);
}
static char formatted[64];
extern "C" MS char *format_hook(const char *fmt, int a, int b)
{
	std::snprintf(formatted, sizeof(formatted), fmt, a, b);
	return formatted;
}
char *va(const char *fmt, ...)
{
	va_list args;
	va_start(args, fmt);
	const int a = va_arg(args, int);
	const int b = va_arg(args, int);
	va_end(args);
	return format_hook(fmt, a, b);
}
extern "C" MS void reliable_hook(LocalClientNum_t client, const char *text)
{
	out->calls = out->calls * 10 + 5;
	out->client = client;
	std::snprintf(out->text, sizeof(out->text), "%s", text);
}
void CL_AddReliableCommand(LocalClientNum_t client, const char *text) { reliable_hook(client, text); }

extern "C" int compare(State *s, void *entry, int kind, unsigned int flags, int index, int length)
{
	options = flags;
	static Entity entities[1536];
	static dvar_t running = {};
	running.type = flags & 4 ? DVAR_TYPE_STRING : DVAR_TYPE_BOOL;
	if (flags & 4)
		running.current.string = flags & 2 ? "-4" : "0";
	else
		running.current.enabled = flags & 2;
	sv_running = *s->running = flags & 1 ? &running : nullptr;
	primaryLocalClient = *s->primary = LOCAL_CLIENT_0;
	g_snd_init = *s->init = flags & 1;
	clientUIActives[0].flags = *s->flags = (flags & 2 ? 0x20 : 0) | (flags & 8 ? 1 : 0);
	*s->entities = entities;
#ifdef T6_STORE_SP
	cg_entitiesArray_sp[0] = entities;
	entities[index].useCount = flags & 16 ? 6 : 5;
	entities[index].packed_bits[1] = flags & 32 ? 1 : 0;
	bitarray<512> bits = {};
	if (index >= MAX_GENTITIES && (flags & 4))
		bits.setBit(index - MAX_GENTITIES);
	cg_fakeEntitiesInuseBitArray_sp[0] = bits;
	std::memcpy(s->bits, &bits, sizeof(bits));
	static cgs_t cgs = {};
	cgs.viewAspect = flags & 8 ? 1.5f : 1.25f;
	cgsArray = *s->cgs = &cgs;
	cgArray = *s->cg = flags & 1 ? reinterpret_cast<cg_t *>(entities) : nullptr;
	com_errorEntered = *s->error = flags & 2;
	clientGameStates[0].flags = s->clients[0].flags = flags & 4 ? 1 : 0;
	static dvar_t standard = {}, wide = {};
	standard.type = wide.type = DVAR_TYPE_INT;
	standard.current.integer = 640;
	wide.current.integer = 1024;
	cg_subtitleWidthStandard = *s->standard = &standard;
	cg_subtitleWidthWidescreen = *s->wide = &wide;
#else
	cg_entitiesArray[0] = entities;
	entities[index].nextState.lerp.useCount = flags & 16 ? 6 : 5;
#endif
	static SndPlayback playback = {}, other = {};
	Result results[2] = {};
	for (int side = 0; side < 2; ++side)
	{
		out = &results[side];
		std::memset(&out->command, 0xBE, sizeof(out->command));
		playback = {};
		playback.id = 137;
		g_snd_playbacksInUse = *s->used = flags;
		g_snd_playbackFreeList = *s->head = flags & 1 ? &other : nullptr;
		g_snd_banksLoading = *s->loading = flags;
		SndNotify cmd = {};
		cmd.type = static_cast<SndNotifyType>(kind);
		switch (kind)
		{
		case SND_NOTIFY_ENT_UPDATE:
			cmd.context.ent_update.handle.handle = index | (5 << 12) | (flags & 64 ? 1 << 19 : 0);
			break;
		case SND_NOTIFY_SUBTITLE:
			cmd.context.subtitle = {static_cast<unsigned int>(length), flags & 16 ? nullptr : "subtitle"};
			break;
		case SND_NOTIFY_LENGTH:
			cmd.context.length = {static_cast<unsigned int>(length), 17};
			break;
		case SND_NOTIFY_PLAYBACK_UPDATE:
			cmd.context.playback_update = {&playback, -1.25f, static_cast<unsigned int>(length), 62};
			break;
		case SND_NOTIFY_PLAYBACK_FREE:
			cmd.context.playback_free.playback = &playback;
			break;
		}
		if (side)
			SND_NotifyProcess(&cmd);
		else
			reinterpret_cast<void (MS *)(const SndNotify *)>(entry)(&cmd);
		out->playback = playback;
		out->head = side ? g_snd_playbackFreeList : *s->head;
		out->used = side ? g_snd_playbacksInUse : *s->used;
		out->loading = side ? g_snd_banksLoading : *s->loading;
	}
	return std::memcmp(&results[0], &results[1], sizeof(Result));
}
