"""Unpredictable and entity events, rumble errors and the killstreak message recipient."""
import game_mp_script as script

METHODS = [
    ("ScrCmd_StopRumble", 0x2D43E0, 0x2D3C40),
    ("GScr_SendKillstreakDamageEvent", 0x2DFF40, 0x2DF800),
]
FUNCTIONS = script.functions(METHODS)


def main(exe):
    script.check(exe, METHODS, "game_mp_events_probe.cpp", ["game_mp/g_scr_main_mp_events_store.cpp", "game_mp/g_utils_mp_store.cpp"],
                 hooks=[("Entity", 0x2C9460, 0x2C7690), ("Format", 0x472000, 0x472CF0),
                        ("Spawn", 0x309F60, 0x30A2D0), ("Link", 0x3E1E30, 0x3E1FA0),
                        ("SetString", 0x50B540, 0x50C6D0), ("Lookup", 0x50AB10, 0x50BCA0)],
                 data=[(0x1EF6A00, 0x1EF4A80), (0x210A6C0, 0x2108740), (0x2275610, 0x2273690)])


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
