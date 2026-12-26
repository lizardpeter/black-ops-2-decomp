"""Check weapon names, stowed weapon clip flags, dirty client models and ammo counts."""
import game_mp_script as script

METHODS = [
    ("GScr_GetAmmoCount", 0x2D04D0, 0x2CFB70),
    ("ScrCmd_SetStowedWeapon", 0x2D2280, 0x2D1AA0),
    ("ScrCmd_ClearStowedWeapon", 0x2D2380, 0x2D1BA0),
    ("ScrCmd_GetStowedWeapon", 0x2D23D0, 0x2D1BF0),
]
FUNCTIONS = script.functions(METHODS)


def main(exe):
    script.check(exe, METHODS, "game_mp_stowed_probe.cpp", ["game_mp/g_scr_main_mp_stowed_store.cpp"],
                 hooks=[("Entity", 0x2C9460, 0x2C7690), ("Player", 0x2C94C0, 0x2C76F0),
                        ("Resolve", 0x655060, 0x652730), ("Count", 0x652D70, 0x650590),
                        ("Clip", 0x651CD0, 0x64F4F0), ("Name", 0x651AB0, 0x64F2D0),
                        ("Add", 0x51D7E0, 0x51E970), ("Intern", 0x50ABE0, 0x50BD70)],
                 data=[(0x2275610, 0x2273690), (0x335D70, 0x3365E0), (0x1EC5350, 0x1EC33D0)])


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
