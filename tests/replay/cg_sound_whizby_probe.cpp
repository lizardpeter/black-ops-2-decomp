// Let both clients reach their own SND_Whizby and SND_WhizbyPath. Capture the actual playback requests.
#include "cgame/cg_sound_spatial_store.h"
#include "sound/snd_whizby_store.h"
#include "sound/snd_playback_store.h"
#include "sound/snd_bank_store.h"
#include <cstring>

#define MS __attribute__((ms_abi))
cg_t *cgArray;
int g_snd_init;
void CG_SoundWhizby(LocalClientNum_t localClientNum, const WeaponDef *weapDef, const vec3_t &shotPosition,
                    const vec3_t &shotDirection, const vec3_t &position);
struct Play
{
	unsigned int alias;
	int fade;
	float attenuation;
	SndEntHandle handle;
	vec3_t position, direction;
	bool notify, playback, paused, scripted;
	float pitch, pitchRate, volume, volumeRate;
};
struct Result
{
	unsigned long long calls;
	vec3_t water;
	float up, down;
	int client, entity, object;
	unsigned int pickedHandle;
	bool hadList;
	unsigned int lookup, hashes[3];
	int numHashes, numPlays;
	Play plays[2];
};
static Result *out;
static SndAlias selected;
static SndAliasList list;
static int options;

float CM_GetWaterHeight(const vec3_t &pos, float up, float down)
{
	out->calls = 10 * out->calls + 1;
	out->water = pos;
	out->up = up;
	out->down = down;
	return options & 1 ? 500.0f : -500.0f;
}
SndEntHandle CG_SndEntHandle(LocalClientNum_t client, int entity)
{
	out->calls = 10 * out->calls + 2;
	out->client = client;
	out->entity = entity;
	return {0x80000u | static_cast<unsigned int>(entity)};
}
unsigned int SND_FindAliasId(const char *name)
{
	out->calls = 10 * out->calls + 3;
	unsigned int id = 0;
	for (; *name; ++name)
		id = id * 31 + static_cast<unsigned char>(*name);
	out->hashes[out->numHashes++] = id;
	return options & 2 ? 0 : id;
}
SndAliasList *SND_BankAliasLookup(unsigned int alias)
{
	out->calls = 10 * out->calls + 4;
	out->lookup = alias;
	return options & 4 ? nullptr : &list;
}
SndAlias *SND_PickSoundAliasFromList(const SndAliasList *aliases, int object, SndEntHandle ent)
{
	out->calls = 10 * out->calls + 5;
	out->object = object;
	out->pickedHandle = ent.handle;
	out->hadList = aliases != nullptr;
	return aliases && !(options & 8) ? &selected : nullptr;
}
void SND_PlayInternal(unsigned int alias, int fade, float attenuation, SndEntHandle ent, const vec3_t *pos,
                      const vec3_t *dir, bool notify, SndPlayback *playback, bool paused, bool scripted,
                      float pitch, float pitchRate, float volume, float volumeRate)
{
	out->calls = 10 * out->calls + 6;
	auto &p = out->plays[out->numPlays++];
	p.alias = alias;
	p.fade = fade;
	p.attenuation = attenuation;
	p.handle = ent;
	p.position = *pos;
	p.direction = *dir;
	p.notify = notify;
	p.playback = playback != nullptr;
	p.paused = paused;
	p.scripted = scripted;
	p.pitch = pitch;
	p.pitchRate = pitchRate;
	p.volume = volume;
	p.volumeRate = volumeRate;
}
extern "C" MS float water_hook(const vec3_t &pos, float up, float down) { return CM_GetWaterHeight(pos, up, down); }
extern "C" MS SndEntHandle handle_hook(LocalClientNum_t c, int e) { return CG_SndEntHandle(c, e); }
extern "C" MS unsigned int hash_hook(const char *name) { return SND_FindAliasId(name); }
extern "C" MS SndAliasList *lookup_hook(unsigned int id) { return SND_BankAliasLookup(id); }
extern "C" MS SndAlias *pick_hook(const SndAliasList *a, int o, SndEntHandle e) { return SND_PickSoundAliasFromList(a, o, e); }
extern "C" MS void play_hook(unsigned int alias, int fade, float attenuation, SndEntHandle ent, const vec3_t *pos,
                             const vec3_t *dir, bool notify, SndPlayback *playback, bool paused, bool scripted,
                             float pitch, float pitchRate, float volume, float volumeRate)
{
	SND_PlayInternal(alias, fade, attenuation, ent, pos, dir, notify, playback, paused, scripted, pitch, pitchRate,
	                 volume, volumeRate);
}

using Path = bool (MS *)(const vec3_t &, const vec3_t &, const vec3_t &, float, vec3_t &, vec3_t &);
extern "C" int path(Path retail, const float *input, int overlap)
{
	vec3_t a[5], b[5];
	std::memset(a, 0xA5, sizeof(a));
	std::memcpy(a, input, 3 * sizeof(vec3_t));
	std::memcpy(b, a, sizeof(a));
	const int start = overlap == 1 ? 0 : 3;
	const int end = overlap == 2 ? 1 : overlap == 3 ? 3 : 4;
	const bool expected = retail(a[0], a[1], a[2], input[9], a[start], a[end]);
	const bool actual = SND_WhizbyPath(b[0], b[1], b[2], input[9], b[start], b[end]);
	return expected != actual || std::memcmp(a, b, sizeof(a));
}

using Client = void (MS *)(LocalClientNum_t, const WeaponDef *, const vec3_t &, const vec3_t &, const vec3_t &);
using Whiz = void (MS *)(SndEntHandle, const vec3_t &, const vec3_t &, const vec3_t &, const vec3_t &,
                         const char *, bool, const char *);
extern "C" int compare(void *entry, cg_t **cg, int *init, int direct, int flags, int distance, const char *name,
                       const char *crack, const float *input)
{
#ifdef T6_STORE_SP
	static cg_sp_t globals;
	vec3_t &center = globals.vieworg;
#else
	static cg_t globals;
	vec3_t &center = globals.refdef.vieworg;
#endif
	*cg = cgArray = reinterpret_cast<cg_t *>(&globals);
	*init = g_snd_init = flags & 16;
	options = flags;
	selected.distMax = distance;
	list.count = flags & 32 ? 0 : 1;
	WeaponDef weapon{};
	weapon.crackSound = crack;
	weapon.whizbySound = name;
	vec3_t shot, dir, pos;
	std::memcpy(&shot, input, 12);
	std::memcpy(&dir, input + 3, 12);
	std::memcpy(&pos, input + 6, 12);
	std::memcpy(&center, input + 9, 12);
	Result a{}, b{};
	const SndEntHandle sound{0x1A34567};
	out = &a;
	if (direct)
		reinterpret_cast<Whiz>(entry)(sound, shot, dir, pos, center, name, flags & 1, crack);
	else
		reinterpret_cast<Client>(entry)(LOCAL_CLIENT_0, &weapon, shot, dir, pos);
	out = &b;
	if (direct)
		SND_Whizby(sound, shot, dir, pos, center, name, flags & 1, crack);
	else
		CG_SoundWhizby(LOCAL_CLIENT_0, &weapon, shot, dir, pos);
	return std::memcmp(&a, &b, sizeof(a));
}
