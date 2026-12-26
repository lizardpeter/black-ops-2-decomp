"""Play and stop sounds, including the tag index search, team masks and loop fades."""
import game_mp_script as script

METHODS = [
    ("ScrCmd_PlaySound", 0x2D3960, 0x2D3180),
    ("ScrCmd_PlaySoundOnTag", 0x2D3AC0, 0x2D32B0),
    ("ScrCmd_PlaySoundToTeam", 0x2D3C70, 0x2D3440),
    ("ScrCmd_PlayLoopSound", 0x2D4060, 0x2D38C0),
    ("ScrCmd_StopLoopSound", 0x2D4160, 0x2D39C0),
    ("ScrCmd_StopSounds", 0x2D4230, 0x2D3A90),
]
FUNCTIONS = script.functions(METHODS + [("G_TagIndex", 0x308450, 0x3087C0)]) + [
    ("t6zm_msstore", "14030B680", "G_PlaySoundAlias")]


def main(exe):
    script.check(exe, METHODS, "game_mp_sound_probe.cpp", ["game_mp/g_scr_main_mp_sound_store.cpp", "game_mp/g_utils_mp_store.cpp"],
                 hooks=[("Entity", 0x2C9460, 0x2C7690), ("Format", 0x472000, 0x472CF0),
                        ("Alias", 0x571700, 0x572A60), ("Spawn", 0x309F60, 0x30A2D0),
                        ("Link", 0x3E1E30, 0x3E1FA0), ("SetString", 0x50B540, 0x50C6D0),
                        ("Lower", 0x51CE90, 0x51E020), ("Bone", 0x3D16A0, 0x3D16C0),
                        ("Lookup", 0x50AB10, 0x50BCA0), ("Config", 0x3D2300, 0x3D23B0),
                        ("Drop", 0x39AEB0, 0x39B150)],
                 data=[(0x1F04878, 0x1F028F8), (0x1EF6A00, 0x1EF4A80), (0x210A6C0, 0x2108740),
                       (0x2275610, 0x2273690), (0x1F04950, 0x1F029D0)])


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
