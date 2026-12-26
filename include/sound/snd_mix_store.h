#pragma once

#include <stddef.h>
#include "universal/q_shared.h"

// CoDMPServer_PC types.h. The Store uses the same three floats and eight point pairs.
struct SndFader
{
	float value;
	float goal;
	float rate;
};
static_assert(sizeof(SndFader) == 12 && offsetof(SndFader, value) == 0 &&
              offsetof(SndFader, goal) == 4 && offsetof(SndFader, rate) == 8);

struct SndCurve
{
	char name[32];
	unsigned int id;
	vec2_t points[8];
};
static_assert(sizeof(SndCurve) == 0x64 && offsetof(SndCurve, points) == 0x24);

void SND_FaderUpdate(SndFader *fader, float dt);
float Snd_DistanceCurveEval(const SndCurve *curve, float dist, float minDist, float maxDist);

struct SndAlias;
float Snd_GetGlobalPriority(const SndAlias *alias, float volume);
