// Sweep each bit independently in both button sets, then randomize flags and check the entire client.
#include "game_mp_script_probe.h"

void PlayerCmd_SetHighlighted(scr_entref_t);
void PlayerCmd_IsInMoveMode(scr_entref_t);
void PlayerCmd_isUsingOffhand(scr_entref_t);
void PlayerCmd_gamepadUsedLast(scr_entref_t);
void PlayerCmd_useButtonPressed(scr_entref_t);
void PlayerCmd_ChangeSeatButtonPressed(scr_entref_t);
void PlayerCmd_attackButtonPressed(scr_entref_t);
void PlayerCmd_actionSlotOneButtonPressed(scr_entref_t);
void PlayerCmd_actionSlotTwoButtonPressed(scr_entref_t);
void PlayerCmd_actionSlotThreeButtonPressed(scr_entref_t);
void PlayerCmd_actionSlotFourButtonPressed(scr_entref_t);
void PlayerCmd_adsButtonPressed(scr_entref_t);
void PlayerCmd_throwButtonPressed(scr_entref_t);
void PlayerCmd_meleeButtonPressed(scr_entref_t);
void PlayerCmd_sprintButtonPressed(scr_entref_t);
void PlayerCmd_jumpButtonPressed(scr_entref_t);
void PlayerCmd_stanceButtonPressed(scr_entref_t);
void PlayerCmd_fragButtonPressed(scr_entref_t);
void PlayerCmd_secondaryOffhandButtonPressed(scr_entref_t);
void PlayerCmd_hasAGrenadePulledBack(scr_entref_t);
void PlayerCmd_IsInVehicle(scr_entref_t);
void PlayerCmd_IsRemoteControlling(scr_entref_t);
void PlayerCmd_IsWeaponViewOnlyLinked(scr_entref_t);
void PlayerCmd_AllowStand(scr_entref_t);
void PlayerCmd_AllowCrouch(scr_entref_t);
void PlayerCmd_AllowProne(scr_entref_t);
void PlayerCmd_AllowLean(scr_entref_t);
void PlayerCmd_AreControlsFrozen(scr_entref_t);
void PlayerCmd_AllowADS(scr_entref_t);
void PlayerCmd_AllowJump(scr_entref_t);
void PlayerCmd_AllowSprint(scr_entref_t);
void PlayerCmd_AllowMelee(scr_entref_t);
void PlayerCmd_AllowSpectateTeam(scr_entref_t);

static void (*const methods[])(scr_entref_t) = {
	PlayerCmd_SetHighlighted,
	PlayerCmd_IsInMoveMode,
	PlayerCmd_isUsingOffhand,
	PlayerCmd_gamepadUsedLast,
	PlayerCmd_useButtonPressed,
	PlayerCmd_ChangeSeatButtonPressed,
	PlayerCmd_attackButtonPressed,
	PlayerCmd_actionSlotOneButtonPressed,
	PlayerCmd_actionSlotTwoButtonPressed,
	PlayerCmd_actionSlotThreeButtonPressed,
	PlayerCmd_actionSlotFourButtonPressed,
	PlayerCmd_adsButtonPressed,
	PlayerCmd_throwButtonPressed,
	PlayerCmd_meleeButtonPressed,
	PlayerCmd_sprintButtonPressed,
	PlayerCmd_jumpButtonPressed,
	PlayerCmd_stanceButtonPressed,
	PlayerCmd_fragButtonPressed,
	PlayerCmd_secondaryOffhandButtonPressed,
	PlayerCmd_hasAGrenadePulledBack,
	PlayerCmd_IsInVehicle,
	PlayerCmd_IsRemoteControlling,
	PlayerCmd_IsWeaponViewOnlyLinked,
	PlayerCmd_AllowStand,
	PlayerCmd_AllowCrouch,
	PlayerCmd_AllowProne,
	PlayerCmd_AllowLean,
	PlayerCmd_AreControlsFrozen,
	PlayerCmd_AllowADS,
	PlayerCmd_AllowJump,
	PlayerCmd_AllowSprint,
	PlayerCmd_AllowMelee,
	PlayerCmd_AllowSpectateTeam,
};
scr_const_t scr_const;
extern "C" MS char *Format(const char *format, int n) { return va(format, n); }

static gclient_t initial, player, expected;
extern "C" int CheckScript(unsigned char *image, const unsigned *offsets, const unsigned *rvas)
{
	auto binary = Context(image, offsets);
	auto source = Context(nullptr, offsets);
	scr_const.none = 8;
	scr_const.freelook = 9;
	scr_const.localplayers = 10;
	*reinterpret_cast<scr_const_t *>(image + offsets[4]) = scr_const;
	unsigned random = 12834;
	auto next = [&]() { return random = random * 1664525u + 1013904223u; };
	for (int seed = 0; seed < 386; ++seed)
	{
		scr_entref_t ref = {9, static_cast<unsigned short>(seed == 384), seed};
		binary.entities[9].client = g_entities[9].client = seed == 385 ? nullptr : &player;
		initial.flags = next();
		initial.ps.pm_flags = seed < 128 ? 0 : next();
		initial.ps.eFlags = next();
		initial.ps.eFlags2 = next();
		initial.ps.linkFlags = next();
		initial.ps.weapFlags = (static_cast<unsigned long long>(next()) << 32) | next();
		initial.ps.weaponstate = seed % 47;
		initial.cmd.lastInput = seed % 3;
		initial.noSpectate = next();
		initial.ps.predictableEventSequence = seed;
		for (int i = 0; i < 4; ++i)
		{
			initial.ps.predictableEvents[i] = next();
			initial.ps.predictableEventParms[i] = next();
		}
		initial.button_bits = {};
		initial.button_bitsSinceLastFrame = {};
		if (seed < 64)
			initial.button_bits.setBit(seed);
		else if (seed < 128)
			initial.button_bitsSinceLastFrame.setBit(seed - 64);
		else
		{
			for (int i = 0; i < 2; ++i)
			{
				initial.button_bits.array[i] = next();
				initial.button_bitsSinceLastFrame.array[i] = next();
			}
		}
		args.count = 2;
		args.strings[0] = seed % 5 + 8;
		args.teams[0] = seed % 10;
		args.integers[0] = seed % 3 - 1;
		args.integers[1] = (seed / 2) % 2;
		for (unsigned i = 0; i < sizeof(methods) / sizeof(methods[0]); ++i)
		{
			memcpy(&player, &initial, sizeof(player));
			RunScript(binary, methods[i], image + rvas[i], ref);
			memcpy(&expected, &player, sizeof(player));
			ScriptResult vm = result;
			memcpy(&player, &initial, sizeof(player));
			RunScript(source, methods[i], nullptr, ref);
			if (memcmp(&player, &expected, sizeof(player)) || memcmp(&vm, &result, sizeof(vm)))
				return (i + 1) * 1000 + seed;
		}
	}
	return 0;
}
