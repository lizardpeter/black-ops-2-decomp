// sound/snd_public_async.cpp: playback handles and the command shared by the Store playback paths.
#pragma once
#ifdef T6_STORE
#include "sound/snd_public_async_store.h"
#include "universal/q_shared.h"

struct SndPlayback
{
	int id;
	float attenuation;
	int lengthMs;
	int playedMs;
	unsigned int aliasId;
	SndEntHandle entHandle;
	SndPlayback *next;
};
static_assert(sizeof(SndPlayback) == 0x20 && __builtin_offsetof(SndPlayback, aliasId) == 0x10 &&
              __builtin_offsetof(SndPlayback, next) == 0x18, "SndPlayback (Store)");

// Names made up for the fields of SndLocal from the PDB (Store g_snd isn't mapped in full).
extern "C" int g_snd_magic;
extern "C" int g_snd_playbackIdCounter;
extern "C" SndPlayback *g_snd_playbackFreeList;
extern "C" unsigned int g_snd_playbacksInUse;

void SND_PlayInternal(unsigned int id, int fadeTimeMs, float attenuation, SndEntHandle entHandle, const vec3_t *position,
                      const vec3_t *direction, bool notify, SndPlayback *playback, bool startPaused, bool setScriptValues,
                      float scriptPitch, float scriptPitchRate, float scriptAttenuation, float scriptAttenuationRate);
int SND_Playback(unsigned int alias, int fadeTimeMs, float attenuation, SndEntHandle entHandle, const vec3_t *position,
                 const vec3_t *direction, bool notify, bool startPaused);
int SND_PlaybackBundle(unsigned int alias, int fadeTimeMs, float attenuation, SndEntHandle entHandle,
                       const vec3_t *position, const vec3_t *direction, bool lengthNotify, bool startPaused,
                       float scriptPitch, float scriptPitchRate, float scriptAttenuation, float scriptAttenuationRate);
#endif
