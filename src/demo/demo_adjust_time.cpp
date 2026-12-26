// demo/demo_playback.cpp (CoDMPServer_PC: demo_playback.obj)
#define T6_SOURCE "demo/demo_playback.cpp"
#ifdef T6_STORE
#include <xmmintrin.h>

#include "demo/demo.h"

namespace
{
// Keep the original 32-bit arithmetic when shifting a time across the wrap.
int ShiftTime(int start, int time, int clipServerTime)
{
	return (int)((unsigned int)start - time + clipServerTime);
}

int AdjustTime(int start, int time, int clipServerTime)
{
	if (start)
	{
		int shifted = ShiftTime(start, time, clipServerTime);
		return shifted > 0 ? shifted : 0;
	}
	return 0;
}

// When an effect began before the clip but hasn't ended, the original computes the fraction elapsed and converts
// it back to milliseconds. The float rounding matters, and CVTTSS2SI returns INT_MIN for 0/0 (B0800).
void AdjustStartTime(int &start, int duration, int time, int clipServerTime)
{
	if (!start)
		return;
	int shifted = ShiftTime(start, time, clipServerTime);
	if (shifted > 0)
	{
		start = shifted;
		return;
	}
	int elapsed = (int)((unsigned int)time - start);
	if ((int)((unsigned int)duration - elapsed) < 0)
	{
		start = 0;
		return;
	}
	float fraction = (float)elapsed / (float)duration;
	int offset = _mm_cvttss_si32(_mm_set_ss(fraction * (float)duration));
	start = (int)((unsigned int)clipServerTime - offset);
}
}

// 1405E5220  demo/demo_playback.cpp:4530. Only the two trajectories use the duration-aware adjustment.
void Demo_AdjustTimeForEntityState(int time, int clipServerTime, entityState_s *es)
{
	es->time2 = AdjustTime(es->time2, time, clipServerTime);
	AdjustStartTime(es->lerp.pos.trTime, es->lerp.pos.trDuration, time, clipServerTime);
	AdjustStartTime(es->lerp.apos.trTime, es->lerp.apos.trDuration, time, clipServerTime);
	if (es->eType == ET_GENERAL)
		es->lerp.u.anonymous.data[0] = AdjustTime(es->lerp.u.anonymous.data[0], time, clipServerTime);
	if (es->eType == ET_MISSILE)
	{
		es->lerp.u.missile.fuseTime = AdjustTime(es->lerp.u.missile.fuseTime, time, clipServerTime);
		es->lerp.u.missile.launchTime = AdjustTime(es->lerp.u.missile.launchTime, time, clipServerTime);
	}
}

namespace
{
// The cases of the 17-entry jump table at 1405E50C4 that adjust an element (he_type_t in the server PDB).
enum he_type_t
{
	HE_TYPE_TEXT = 1,
	HE_TYPE_VALUE = 2,
	HE_TYPE_SCORE = 7,
	HE_TYPE_MATERIAL = 8,
	HE_TYPE_TIMER_DOWN = 9,
	HE_TYPE_PERKS = 16,
};

void AdjustTransition(int &start, short &duration, int time, int clipServerTime)
{
	if (!start)
		return;
	if (start > time || (int)((unsigned int)start + duration) > time)
		start = ShiftTime(start, time, clipServerTime);
	else
	{
		start = 0;
		duration = 0;
	}
}

// Scale changes use just the end time. The text path may have already shifted a future start (B0803).
void AdjustScale(int &start, short &duration, int time, int clipServerTime, bool text)
{
	if (!start)
		return;
	if (text && start > time)
		start = ShiftTime(start, time, clipServerTime);
	if ((int)((unsigned int)start + duration) > time)
		start = ShiftTime(start, time, clipServerTime);
	else
	{
		start = 0;
		duration = 0;
	}
}

void AdjustDecay(hudelem_s *elem, int time, int clipServerTime)
{
	const int birth = elem->fxBirthTime;
	if (!birth)
		return;
	const int shifted = ShiftTime(birth, time, clipServerTime);
	if (birth > time)
	{
		elem->fxBirthTime = shifted;
		return;
	}
	const int start = (int)((unsigned int)birth + elem->fxDecayStartTime);
	const int end = (int)((unsigned int)start + elem->fxDecayDuration);
	if (start <= time && end <= time)
	{
		elem->flags |= 0x200;
		elem->fxBirthTime = 0;
		elem->fxDecayStartTime = 0;
	}
	else if (shifted < 0)
	{
		// The original subtracts the remaining time, even when that wraps the 16-bit field (B0804).
		elem->fxBirthTime = clipServerTime;
		if (start > time)
			elem->fxDecayStartTime = (unsigned short)((unsigned int)clipServerTime + time - start);
		else
		{
			elem->fxDecayStartTime = 0;
			elem->fxDecayDuration = (unsigned short)((unsigned int)clipServerTime + time - end);
		}
	}
	else
	{
		// Both calculations read the already adjusted fields, including the new birth time (B0804).
		elem->fxBirthTime = shifted;
		elem->fxDecayStartTime = (unsigned short)((unsigned int)shifted + elem->fxDecayStartTime - time + clipServerTime);
		if (start <= time)
			elem->fxDecayDuration = (unsigned short)((unsigned int)shifted + elem->fxDecayStartTime +
			                                         elem->fxDecayDuration - time);
	}
}
}

// 1405E4C60  demo/demo_playback.cpp:3989. The index was used by the server's Demo_Printf traces.
void Demo_AdjustTimeForPlayerStateHudElement(int time, int clipServerTime, int index, hudelem_s *elem)
{
	(void)index;
	switch (elem->type)
	{
	case HE_TYPE_TEXT:
		AdjustDecay(elem, time, clipServerTime);
		AdjustTransition(elem->fadeStartTime, elem->fadeTime, time, clipServerTime);
		AdjustTransition(elem->moveStartTime, elem->moveTime, time, clipServerTime);
		AdjustScale(elem->fontScaleStartTime, elem->fontScaleTime, time, clipServerTime, true);
		break;
	case HE_TYPE_VALUE:
		AdjustDecay(elem, time, clipServerTime);
		break;
	case HE_TYPE_SCORE:
	case HE_TYPE_PERKS:
		AdjustTransition(elem->fadeStartTime, elem->fadeTime, time, clipServerTime);
		break;
	case HE_TYPE_MATERIAL:
		AdjustTransition(elem->fadeStartTime, elem->fadeTime, time, clipServerTime);
		AdjustTransition(elem->moveStartTime, elem->moveTime, time, clipServerTime);
		AdjustScale(elem->scaleStartTime, elem->scaleTime, time, clipServerTime, false);
		break;
	case HE_TYPE_TIMER_DOWN:
		if (elem->time)
			elem->time = elem->time > time ? ShiftTime(elem->time, time, clipServerTime) : 0;
		break;
	}
}

// 1405E5110  demo/demo_playback.cpp:4476. Shift archival elements first, then current ones, then shellshock.
void Demo_AdjustTimeForPlayerState(int time, int clipServerTime, playerState_s *ps)
{
	for (int i = 0; i < 31; ++i)
		Demo_AdjustTimeForPlayerStateHudElement(time, clipServerTime, i, &ps->hud.archival[i]);
	for (int i = 0; i < 31; ++i)
		Demo_AdjustTimeForPlayerStateHudElement(time, clipServerTime, i, &ps->hud.current[i]);
	AdjustStartTime(ps->shellshockTime, ps->shellshockDuration, time, clipServerTime);
}
#endif
