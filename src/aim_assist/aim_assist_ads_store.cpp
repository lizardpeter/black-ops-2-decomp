// aim_assist/aim_assist.cpp, Store build: the part of aim_assist.cpp that needs the theater's state (tests/replay builds that
// file for the host, without it).
#ifdef T6_STORE
#include "aim_assist/aim_assist.h"
#include "cgame/cg_local.h"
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

bool AimTarget_IsTargetVisible(LocalClientNum_t localClientNum, const centity_t *targetEnt);

// 00405CB0  aim_assist/aim_assist.cpp:917 (inlined)
static bool AimAssist_DoBoundsIntersectCenterBox(const vec2_t &clipMins, const vec2_t &clipMaxs, float clipHalfWidth, float clipHalfHeight)
{
	const bool inWidth = clipHalfWidth >= clipMins.x && !(-clipHalfWidth > clipMaxs.x);
	const bool inHeight = clipHalfHeight >= clipMins.y && !(-clipHalfHeight > clipMaxs.y);
	return inWidth && inHeight;
}

// 00406730  aim_assist/aim_assist.cpp:1309 (1400ABE60): the first in range, in the region round the crosshair, and in sight
AimScreenTarget *AimAssist_GetBestTarget(AimAssistGlobals *aaGlob, float range, float regionWidth, float regionHeight)
{
	const float rangeSqr = range * range;
	for (int i = 0; i < aaGlob->screenTargetCount; ++i)
	{
		AimScreenTarget *target = &aaGlob->screenTargets[i];
		if (!(rangeSqr >= target->distSqr))
			continue;
		if (!AimAssist_DoBoundsIntersectCenterBox(target->clipMins, target->clipMaxs, regionWidth, regionHeight))
			continue;
		if (AimTarget_IsTargetVisible(aaGlob->localClientNum, CG_GetEntity(aaGlob->localClientNum, target->entIndex)))
			return target;
	}
	return nullptr;
}
#endif
