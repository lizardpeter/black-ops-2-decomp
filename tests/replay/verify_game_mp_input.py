"""All player button positions, frame latches, permission masks and ADS event wrapping."""
import game_mp_script as script

METHODS = [
    ("PlayerCmd_SetHighlighted", 0x26E420, 0x26CE30),
    ("PlayerCmd_IsInMoveMode", 0x26EB90, 0x26D5A0),
    ("PlayerCmd_isUsingOffhand", 0x26EFA0, 0x26D9B0),
    ("PlayerCmd_gamepadUsedLast", 0x272630, 0x271040),
    ("PlayerCmd_useButtonPressed", 0x272760, 0x271170),
    ("PlayerCmd_ChangeSeatButtonPressed", 0x2728C0, 0x2712D0),
    ("PlayerCmd_attackButtonPressed", 0x272A00, 0x271410),
    ("PlayerCmd_actionSlotOneButtonPressed", 0x272B40, 0x271550),
    ("PlayerCmd_actionSlotTwoButtonPressed", 0x272C80, 0x271690),
    ("PlayerCmd_actionSlotThreeButtonPressed", 0x272DC0, 0x2717D0),
    ("PlayerCmd_actionSlotFourButtonPressed", 0x272F00, 0x271910),
    ("PlayerCmd_adsButtonPressed", 0x273040, 0x271A50),
    ("PlayerCmd_throwButtonPressed", 0x273180, 0x271B90),
    ("PlayerCmd_meleeButtonPressed", 0x2732C0, 0x271CD0),
    ("PlayerCmd_sprintButtonPressed", 0x273400, 0x271E10),
    ("PlayerCmd_jumpButtonPressed", 0x273600, 0x272010),
    ("PlayerCmd_stanceButtonPressed", 0x273740, 0x272150),
    ("PlayerCmd_fragButtonPressed", 0x273880, 0x272290),
    ("PlayerCmd_secondaryOffhandButtonPressed", 0x2739C0, 0x2723D0),
    ("PlayerCmd_hasAGrenadePulledBack", 0x274740, 0x273150),
    ("PlayerCmd_IsInVehicle", 0x279C50, 0x278760),
    ("PlayerCmd_IsRemoteControlling", 0x279D80, 0x278890),
    ("PlayerCmd_IsWeaponViewOnlyLinked", 0x279EB0, 0x2789C0),
    ("PlayerCmd_AllowStand", 0x279FE0, 0x278AF0),
    ("PlayerCmd_AllowCrouch", 0x27A140, 0x278C50),
    ("PlayerCmd_AllowProne", 0x27A2A0, 0x278DB0),
    ("PlayerCmd_AllowLean", 0x27A400, 0x278F10),
    ("PlayerCmd_AreControlsFrozen", 0x27ECA0, 0x27D050),
    ("PlayerCmd_AllowADS", 0x27F9B0, 0x27DD60),
    ("PlayerCmd_AllowJump", 0x27FB60, 0x27DF10),
    ("PlayerCmd_AllowSprint", 0x27FCC0, 0x27E070),
    ("PlayerCmd_AllowMelee", 0x27FE20, 0x27E1D0),
    ("PlayerCmd_AllowSpectateTeam", 0x2804C0, 0x27E870),
]
FUNCTIONS = script.functions(METHODS)


def main(exe):
    script.check(exe, METHODS, "game_mp_input_probe.cpp", ["game_mp/g_client_script_cmd_mp_input_store.cpp"],
                 hooks=[("Format", 0x472000, 0x472CF0)],
                 data=[(0x1EF6A00, 0x1EF4A80)])  # scr_const


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
