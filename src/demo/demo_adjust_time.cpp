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
#endif
