#ifdef T6_STORE
#include "sound/snd_mix_store.h"
#include "sound/snd_bank_store.h"
#include <math.h>

// CoDMPServer_PC 008AA5E0, Store MP 140559FE0
void SND_FaderUpdate(SndFader *fader, float dt)
{
	const float delta = fader->goal - fader->value;
	const float direction = delta >= 0.0f ? 1.0f : -1.0f;
	const float remaining = fabsf(delta);
	const float step = fader->rate * dt;
	const float change = remaining - step >= 0.0f ? step : remaining;
	fader->value = fader->rate > 0.0f ? fader->value + change * direction : fader->goal;
}

// Store MP 140571CB0 combines the outer leg of 008C8C50 with Snd_CurveEval (008C6630).
// B0775: no separate near curve. A zero-width interval still goes through DIVSS.
float Snd_DistanceCurveEval(const SndCurve *curve, float dist, float minDist, float maxDist)
{
	float x = (dist - minDist) / (maxDist - minDist);
	if (x >= 1.0f)
		x = 1.0f;
	else if (!(x > 0.0f))
		x = 0.0f;

	const vec2_t *points = curve->points;
	if (!(x > points[0].x))
		return points[0].y;
	if (x >= points[7].x)
		return points[7].y;
	for (int i = 1; i < 8; ++i)
	{
		const vec2_t &a = points[i - 1], &b = points[i];
		if (!(x > b.x) && x >= a.x)
		{
			const float t = (x - a.x) / (b.x - a.x);
			return (1.0f - t) * a.y + t * b.y;
		}
	}
	return 0.0f;
}

// CoDMPServer_PC 008C5FE0, Store MP 140571C10. Only the thresholds are normalized.
float Snd_GetGlobalPriority(const SndAlias *alias, float volume)
{
	const float low = alias->minPriorityThreshold * (1.0f / 255.0f);
	const float high = alias->maxPriorityThreshold * (1.0f / 255.0f);
	if (!(volume > low))
		return alias->minPriority;
	if (volume >= high)
		return alias->maxPriority;
	const float t = high == low ? 0.5f : (volume - low) / (high - low);
	return alias->minPriority * (1.0f - t) + alias->maxPriority * t;
}
#endif
