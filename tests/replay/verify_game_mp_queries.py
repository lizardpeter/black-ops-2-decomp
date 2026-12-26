"""Script sound, water height, vehicle and brush center queries."""
import game_mp_script as script

METHODS = [
    ("GScr_GetBrushModelCenter", 0x2D0870, 0x2CFF10),
    ("ScrCmd_SoundExists", 0x2D3810, 0x2D3030),
    ("ScrCmd_SoundGetPlaybackTime", 0x2D38E0, 0x2D3100),
    ("GScr_GetWaterHeight", 0x2DE9F0, 0x2DE2B0),
    ("GScr_IsVehicle", 0x2ECAF0, 0x2EC990),
]
FUNCTIONS = script.functions(METHODS)


def main(exe):
    script.check(exe, METHODS, "game_mp_queries_probe.cpp", ["game_mp/g_scr_main_mp_queries_store.cpp"],
                 hooks=[("Format", 0x472000, 0x472CF0), ("PointerType", 0x51D600, 0x51E790),
                        ("Alias", 0x571700, 0x572A60), ("Lookup", 0x562440, 0x5637A0),
                        ("Playback", 0x562610, 0x563970), ("Water", 0x38BAD0, 0x38BEA0),
                        ("PushVector", 0x51DA40, 0x51EBD0)],
                 data=[(0x2275610, 0x2273690), (0x24A3584, 0x24A1604)])


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
