"""Player weapon state and revive transitions, exercising the level and entity clients separately."""
import game_mp_script as script

METHODS = [
    ("PlayerCmd_IsFiring", 0x26E490, 0x26CEA0),
    ("PlayerCmd_IsMeleeing", 0x26E5A0, 0x26CFB0),
    ("PlayerCmd_IsSwitchingWeapons", 0x26E6A0, 0x26D0B0),
    ("PlayerCmd_IsReloading", 0x26E7A0, 0x26D1B0),
    ("PlayerCmd_IsThrowingGrenade", 0x26E8A0, 0x26D2B0),
    ("PlayerCmd_getOffhandSecondaryClass", 0x26FE80, 0x26E890),
    ("PlayerCmd_WeaponPlayEjectBrass", 0x270670, 0x26F080),
    ("PlayerCmd_getLockOnRadius", 0x270750, 0x26F160),
    ("PlayerCmd_getLockOnSpeed", 0x270850, 0x26F260),
    ("PlayerCmd_inventoryButtonPressed", 0x273B00, 0x272510),
    ("PlayerCmd_playerADS", 0x273C70, 0x272680),
    ("PlayerCmd_pingPlayer", 0x273D70, 0x272780),
    ("PlayerCmd_GetViewmodel", 0x273F30, 0x272940),
    ("PlayerCmd_UndoLastStand", 0x279250, 0x277D60),
    ("PlayerCmd_TurnedHuman", 0x279450, 0x277F60),
    ("PlayerCmd_SetCurrentSpectatorClient", 0x27B820, 0x27A330),
    ("PlayerCmd_SetOffhandVisible", 0x280CE0, 0x27F090),
    ("PlayerCmd_StartRevive", 0x281CF0, 0x2800A0),
    ("PlayerCmd_StopRevive", 0x281DC0, 0x280170),
    ("PlayerCmd_SetLastStandPrevWeap", 0x282970, 0x280FB0),
    ("PlayerCmd_ReLinkToTurret", 0x283240, 0x281880),
    ("PlayerCmd_isCarryingTurret", 0x284060, 0x2826A0),
]
FUNCTIONS = script.functions(METHODS)


def main(exe):
    script.check(exe, METHODS, "game_mp_player_status_probe.cpp",
                 ["game_mp/g_client_script_cmd_mp_player_status_store.cpp", "bgame/bg_weapons_def.cpp"],
                 hooks=[("Format", 0x472000, 0x472CF0), ("AddString", 0x51D900, 0x51EA90),
                        ("Resolve", 0x655060, 0x652730)],
                 data=[(0x1EF6A00, 0x1EF4A80), (0x210A6C0, 0x2108740),
                       (0x265D3B0, 0x265B430), (0x2275610, 0x2273690), (0x335D70, 0x3365E0)])


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
