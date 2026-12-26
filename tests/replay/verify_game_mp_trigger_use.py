"""Trigger team inclusion and exclusion, trigger notification and use callbacks."""
import game_mp_script as script

METHODS = [
    ("ScrCmd_UseBy", 0x2D2D30, 0x2D2550),
    ("GScr_SetTeamForTrigger", 0x2E91E0, 0x2E8CB0),
    ("GScr_SetExcludeTeamForTrigger", 0x2E9330, 0x2E8E00),
]
FUNCTIONS = script.functions(METHODS)


def main(exe):
    script.check(exe, METHODS, "game_mp_trigger_use_probe.cpp", ["game_mp/g_scr_main_mp_trigger_use_store.cpp"],
                 hooks=[("Entity", 0x2C9460, 0x2C7690), ("Format", 0x472000, 0x472CF0),
                        ("EntityId", 0x5104B0, 0x511640), ("Object", 0x51D750, 0x51E8E0),
                        ("Find", 0x510420, 0x5115B0), ("Notify", 0x51B6E0, 0x51C870)],
                 data=[(0x1EF6A00, 0x1EF4A80), (0x2275610, 0x2273690),
                       (0xA53D88, 0xA51D88), (0xA4FDF0, 0xA4DDF0)])


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
