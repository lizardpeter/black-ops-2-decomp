// sound/snd_public_async.cpp, Store: the bullet path relative to the listener.
#pragma once
#ifdef T6_STORE
#include "sound/snd_public_async_store.h"

bool SND_WhizbyPath(const vec3_t &p1, const vec3_t &p2, const vec3_t &p3, float r, vec3_t &start, vec3_t &end);
void SND_Whizby(SndEntHandle sndEnt, const vec3_t &shotPosition, const vec3_t &shotDirection, const vec3_t &position,
                const vec3_t &center, const char *whizbySound, bool isUnderwater, const char *crackSound);
#endif
