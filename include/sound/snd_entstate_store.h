// Store sound-thread copies of entity positions, from the server PDB's SndEntState.
#pragma once
#ifdef T6_STORE
#include "sound/snd_public_async_store.h"

struct SndEntState
{
	SndEntHandle handle;
	vec3_t origin;
	vec3_t velocity;
	vec3_t orientation[3];
	unsigned int lastUsed;
	unsigned int hasPosition;
	SndEntState *next;
};
static_assert(sizeof(SndEntState) == 0x50 && __builtin_offsetof(SndEntState, lastUsed) == 0x40 &&
              __builtin_offsetof(SndEntState, hasPosition) == 0x44 &&
              __builtin_offsetof(SndEntState, next) == 0x48, "Store SndEntState");

SndEntState *SND_FindEntState(SndEntHandle handle, bool createNew);
bool SND_GetEntPosition(SndEntHandle handle, vec3_t &origin, vec3_t &velocity, vec3_t *const orientation);
void SNDL_SetEntState(SndEntHandle handle, const vec3_t &origin, const vec3_t &velocity, const vec3_t *const orientation);
#ifndef T6_STORE_SP
void SND_EntStateFrame();
#endif
#endif
