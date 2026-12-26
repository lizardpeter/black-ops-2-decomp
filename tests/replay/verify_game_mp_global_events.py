"""Temporary events for stopping all rumbles and restoring destructible pieces."""
import game_mp_script as script

METHODS = [
    ("Scr_StopAllRumbles", 0x2E6960, 0x2E6360),
    ("GScr_EnableAllDestructiblePieces", 0x2ECED0, 0x2ECD70),
]
FUNCTIONS = script.functions(METHODS)


def main(exe):
    script.check(exe, METHODS, "game_mp_global_events_probe.cpp", ["game_mp/g_scr_main_mp_global_events_store.cpp", "game_mp/g_utils_mp_store.cpp"],
                 hooks=[("Spawn", 0x309F60, 0x30A2D0), ("Link", 0x3E1E30, 0x3E1FA0),
                        ("SetString", 0x50B540, 0x50C6D0)],
                 data=[(0x1EF6A00, 0x1EF4A80), (0x21FF634, 0x21FD6B4)])


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
