// enhanced/aim_assist/aim_assist.cpp: AimAssist_UpdateMouseInput with the melee-charge output always defined
// (P0088, records/bugs.tsv B0016). The faithful file is src/aim_assist/aim_assist.cpp.
//
// The faithful function fills output->pitch and output->yaw but leaves meleeChargeYaw, meleeChargeEnt and
// meleeChargeDist to AimAssist_ApplyAutoMelee, which it skips when aim assist isn't initialized for the client or
// the weapon is in a low-ready/crawl state (0x38-0x3A). CL_MouseMove's SetMeleeChargeCmd then copies
// meleeChargeEnt/meleeChargeDist from the (uninitialised) output straight into the usercmd that goes to the server,
// so a skipped melee update sends whatever was on the stack as the melee-charge entity. The server copies it into
// playerState.meleeChargeEnt once PM_MeleeChargeIsValid passes (which only rejects the 0x3FF "none" sentinel), so a
// stale value becomes a real melee-charge entity on the host.
//
// The fix sets the "no charge" default (meleeChargeEnt 0x3FF, meleeChargeDist 0, meleeChargeYaw 0) before either
// skip, exactly the values ApplyAutoMelee itself writes first when it does run. When ApplyAutoMelee runs the result
// is unchanged (it re-sets these, then may fill a found target); when it is skipped the output is now the defined
// "none" instead of stack garbage, so CL_MouseMove sends no stale melee charge.
#define T6_ASSERT_DIR "c:\\t6\\code\\src\\aim_assist\\"
#define T6_ASSERT_FILE T6_ASSERT_DIR "aim_assist.cpp"
#define T6_SOURCE "aim_assist/aim_assist.cpp"

#include "aim_assist/aim_assist.h"

#include "t6_assert.h"

enum
{
	WEAPON_LOWREADY_LOOP = 0x38,  // weaponstate_t
	WEAPON_CRAWL_IN = 0x3A,
	MELEE_CHARGE_ENT_NONE = 0x3FF,  // (1 << 10) - 1, the server's "no melee charge" sentinel (bg_pmove.cpp)
};

// 004096C0  aim_assist/aim_assist.cpp:2762 (enhanced: the melee-charge output is always defined, B0016/P0088)
void AimAssist_UpdateMouseInput(const AimInput *input, AimOutput *output)
{
	assert_at(2769, input);
	assert_at(2770, output);
	output->pitch = input->pitch;
	output->yaw = input->yaw;
	// P0088 (B0016): define the melee-charge output up front so a skipped AimAssist_ApplyAutoMelee can't leave stack
	// garbage for CL_MouseMove's SetMeleeChargeCmd to send. These are the values ApplyAutoMelee writes first thing.
	output->meleeChargeYaw = 0.0f;
	output->meleeChargeEnt = MELEE_CHARGE_ENT_NONE;
	output->meleeChargeDist = 0;
	AimAssistGlobals *aaGlob = &aaGlobArray[input->localClientNum];
	if (!aaGlob->initialized)
		return;
	AimAssist_UpdateTweakables(input, input->localClientNum);
	AimAssist_UpdateAdsLerp(input);
	if (aaGlob->ps.weaponstate < WEAPON_LOWREADY_LOOP || aaGlob->ps.weaponstate > WEAPON_CRAWL_IN)
		AimAssist_ApplyAutoMelee(input, output);
	aaGlob->prev_button_bits = input->button_bits;
}
