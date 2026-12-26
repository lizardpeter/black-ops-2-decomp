"""Model changes and DObj bounds, turret pitch, vehicle usability and ground reference removal."""
import game_mp_script as script

METHODS = [
    ("ScrCmd_SetModel", 0x2D4660, 0x2D3EC0),
    ("ScrCmd_SetEnemyModel", 0x2D46B0, 0x2D3F10),
    ("ScrCmd_MakeUsable", 0x2D5250, 0x2D4AB0),
    ("ScrCmd_Hide", 0x2D53A0, 0x2D4C00),
    ("GScr_RestoreDefaultDropPitch", 0x2DE770, 0x2DE030),
]
FUNCTIONS = script.functions(METHODS + [
    ("SetModelInternal", 0x2D45C0, 0x2D3E20),
    ("G_ClearGroundEntityRefs", 0x30A070, 0x30A3E0),
])


def main(exe):
    script.check(exe, METHODS, "game_mp_models_probe.cpp", ["game_mp/g_scr_main_mp_models_store.cpp", "game_mp/g_utils_mp_store.cpp"],
                 hooks=[("Entity", 0x2C9460, 0x2C7690), ("Update", 0x3086A0, 0x308A10),
                        ("Link", 0x3E1E30, 0x3E1FA0), ("Contents", 0x4A2A50, 0x4A36E0),
                        ("Bounds", 0x4A18D0, 0x4A2560), ("Bone", 0x3D16A0, 0x3D16C0),
                        ("Lookup", 0x50AB10, 0x50BCA0), ("Hide", 0x31C5B0, 0x31CC80),
                        ("Pitch", 0x3474F0, 0x347CA0)],
                 data=[(0x3FCE1A0, 0x3FCC220), (0x1EF6A00, 0x1EF4A80), (0x210A6C0, 0x2108740),
                       (0x2275610, 0x2273690), (0x3F85390, 0x3F83410)])


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
