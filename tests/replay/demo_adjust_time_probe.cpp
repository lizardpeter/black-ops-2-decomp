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

void Demo_AdjustTimeForPlayerStateHudElement(int time, int clipServerTime, int index, hudelem_s *elem);
void Demo_AdjustTimeForPlayerState(int time, int clipServerTime, playerState_s *ps);

extern "C" void AdjustHud(void *original, int time, int clipServerTime, int index, hudelem_s *elem)
{
	using Function = void (__attribute__((ms_abi)) *)(int, int, int, hudelem_s *);
	if (original)
		((Function)original)(time, clipServerTime, index, elem);
	else
		Demo_AdjustTimeForPlayerStateHudElement(time, clipServerTime, index, elem);
}

extern "C" void AdjustPlayer(void *original, int time, int clipServerTime, playerState_s *ps)
{
	using Function = void (__attribute__((ms_abi)) *)(int, int, playerState_s *);
	if (original)
		((Function)original)(time, clipServerTime, ps);
	else
		Demo_AdjustTimeForPlayerState(time, clipServerTime, ps);
}
