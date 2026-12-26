"""Set, remove and enumerate player and weapon perks, including the unknown name error."""
import game_mp_script as script

METHODS = [
    ("PlayerCmd_SetPerk", 0x2820F0, 0x2804A0),
    ("PlayerCmd_HasPerk", 0x282220, 0x2805D0),
    ("PlayerCmd_GetPerks", 0x2823A0, 0x280750),
    ("PlayerCmd_UnsetPerk", 0x2824B0, 0x280860),
]
FUNCTIONS = script.functions(METHODS)


def main(exe):
    script.check(exe, METHODS, "game_mp_perks_probe.cpp", ["game_mp/g_client_script_cmd_mp_perks_store.cpp", "bgame/bg_perks_store.cpp"],
                 hooks=[("Format", 0x472000, 0x472CF0), ("Index", 0x6230C0, 0x622920),
                        ("Viewmodel", 0x6448B0, 0x642460), ("Has", 0x624010, 0x623870),
                        ("Add", 0x51D7E0, 0x51E970), ("Start", 0x51DB20, 0x51ECB0),
                        ("Append", 0x51DBA0, 0x51ED30)],
                 data=[(0x2275610, 0x2273690), (0x915E50, 0x913E50)],
                 fakes=("BG_GetPerkIndexForName", "BG_WeaponHasPerk"))


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
