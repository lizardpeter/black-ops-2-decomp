// demo/demo_playback.cpp: call the Store's implementation using the Windows x64 ABI.
#include "demo/demo.h"

extern "C" void AdjustEntity(void *original, int time, int clipServerTime, entityState_s *es)
{
	using Function = void (__attribute__((ms_abi)) *)(int, int, entityState_s *);
	if (original)
		((Function)original)(time, clipServerTime, es);
	else
		Demo_AdjustTimeForEntityState(time, clipServerTime, es);
}
