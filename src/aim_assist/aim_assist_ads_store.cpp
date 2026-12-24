// aim_assist/aim_assist.cpp, Store build: the part of aim_assist.cpp that needs the theater's state (tests/replay builds that
// file for the host, without it).
#ifdef T6_STORE
#include "aim_assist/aim_assist.h"
#include "client/client.h"
#include "demo/demo.h"

// 004082B0  aim_assist/aim_assist.cpp:430 (1400A9EE0): on a turret that aims by a button, all or nothing
void AimAssist_UpdateAdsLerp(const AimInput *input)
{
	AimAssistGlobals *aaGlob = &aaGlobArray[input->localClientNum];
	if (Demo_IsPlaying())
	{
		aaGlob->adsLerp = 0.0f;
		return;
	}
	aaGlob->adsLerp = aaGlob->ps.fWeaponPosFrac;
	if ((aaGlob->ps.eFlags & 0x300) && input->button_bits.testBit(BUTTON_ADS))
		aaGlob->adsLerp = 1.0f;
}
#endif
