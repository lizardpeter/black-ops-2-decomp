"""Winner configstring updates, map heading and session versus game mode bits."""
import game_mp_script as script

METHODS = [
    ("GScr_GetNorthYaw", 0x2E0780, 0x2E0040),
    ("GScr_SetWinningPlayer", 0x2E2DF0, 0x2E27F0),
    ("GScr_SetWinningTeam", 0x2E2F10, 0x2E2910),
    ("Scr_IsSplitscreen", 0x2E69F0, 0x2E63F0),
    ("Scr_IsLocalGame", 0x2E6A70, 0x2E6470),
]
FUNCTIONS = script.functions(METHODS)


def main(exe):
    script.check(exe, METHODS, "game_mp_winner_probe.cpp", ["game_mp/g_scr_main_mp_winner_store.cpp"],
                 hooks=[("Format", 0x472000, 0x472CF0), ("Config", 0x3D2300, 0x3D23B0),
                        ("GetKey", 0x472180, 0x472E70), ("SetKey", 0x4724D0, 0x4731C0),
                        ("Compare", 0x471C80, 0x472970)],
                 data=[(0x3ED8224, 0x3ED62A4), (0x3ED9A14, 0x3ED7A94),
                       (0x210A6C0, 0x2108740), (0x2275610, 0x2273690), (0x8A7DD8, 0x8A5DD8)])


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
