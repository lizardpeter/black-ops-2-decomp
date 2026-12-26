"""Spawn point weights, spawn reset and both forms of the bounds telefrag query."""
import game_mp_script as script

METHODS = [
    ("GScr_positionWouldTelefrag", 0x2D9790, 0x2D90B0),
    ("GScr_BoundsWouldTelefrag", 0x2D9820, 0x2D9140),
    ("GScr_RecordUsedSpawnPoint", 0x2D9860, 0x2D9180),
    ("GScr_ClearSpawnPoints", 0x2ECF70, 0x2ECE10),
    ("GScr_ClearSpawnPointsBaseWeight", 0x2ECFC0, 0x2ECE60),
    ("GScr_SetSpawnPointsBaseWeight", 0x2ED0C0, 0x2ECF60),
]
FUNCTIONS = script.functions(METHODS + [("_Scr_BoundsWouldTelefrag", 0x2D9660, 0x2D8F80)])


def main(exe):
    script.check(exe, METHODS, "game_mp_spawn_area_probe.cpp", ["game_mp/g_scr_main_mp_spawn_area_store.cpp"],
                 hooks=[("Area", 0x38FFE0, 0x3903B0), ("Weight", 0x2FD050, 0x2FD230),
                        ("Fill", 0x870A4E, 0x86E53E)],
                 data=[(0x3E49810, 0x3E47890), (0x8706C0, 0x86E1B0)])


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
