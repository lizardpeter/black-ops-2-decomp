"""Zombie barrier state changes and collision model updates."""
import game_mp_script as script

METHODS = [
    ("GScr_SetZBarrierPieceState", 0x2F3E10, 0x2F3FF0),
    ("GScr_SetZBarrierColModel", 0x2F41B0, 0x2F4390),
]
FUNCTIONS = script.functions(METHODS)


def main(exe):
    script.check(exe, METHODS, "game_mp_barrier_update_probe.cpp", ["game_mp/g_scr_main_mp_barrier_update_store.cpp"],
                 hooks=[("Index", 0x2F3C50, 0x2F3E30), ("Format", 0x472000, 0x472CF0),
                        ("Lower", 0x51CE90, 0x51E020), ("PieceState", 0x25CAC0, 0x25B570),
                        ("Model", 0x307D70, 0x3080E0), ("Update", 0x3086A0, 0x308A10),
                        ("Link", 0x3E1E30, 0x3E1FA0), ("Contents", 0x4A2A50, 0x4A36E0),
                        ("Bounds", 0x4A18D0, 0x4A2560)],
                 data=[(0x3FCE1A0, 0x3FCC220), (0x1EF6A00, 0x1EF4A80),
                       (0x2275610, 0x2273690), (0x3F85390, 0x3F83410)])


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
