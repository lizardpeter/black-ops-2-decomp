"""Weapon classifications and script lists using the original name tables."""
import game_mp_script as script

METHODS = [
    ("GScr_WeaponType", 0x2DA560, 0x2D9E80),
    ("GScr_WeaponClass", 0x2DA5E0, 0x2D9F00),
    ("GScr_WeaponInventoryType", 0x2DA840, 0x2DA160),
    ("GScr_GetWeaponSupportedAttachments", 0x2DAA60, 0x2DA380),
    ("GScr_WeaponAltWeaponName", 0x2DB0F0, 0x2DAA10),
    ("GScr_WeaponDualWieldWeaponName", 0x2DB1A0, 0x2DAAC0),
    ("GScr_GetWatcherWeapons", 0x2DB300, 0x2DAC20),
    ("GScr_GetRetrievableWeapons", 0x2DB390, 0x2DACB0),
]
FUNCTIONS = script.functions(METHODS)


def main(exe):
    script.check(exe, METHODS, "game_mp_weapon_categories_probe.cpp",
                 ["game_mp/g_scr_main_mp_weapon_categories_store.cpp", "bgame/bg_weapons_def.cpp", "bgame/bg_weapons_name_store.cpp",
                  "bgame/bg_weapons_type_names_store.cpp", "bgame/bg_weapons_attachment_store.cpp"],
                 hooks=[("Format", 0x472000, 0x472CF0), ("Resolve", 0x655060, 0x652730),
                        ("Verify", 0x2CFEF0, 0x2CF590), ("Intern", 0x50ABE0, 0x50BD70),
                        ("Add", 0x51D7E0, 0x51E970), ("Start", 0x51DB20, 0x51ECB0),
                        ("Append", 0x51DBA0, 0x51ED30), ("Dual", 0x65A370, 0x657A60),
                        ("Alt", 0x65B6C0, 0x658DB0), ("DualWeapon", 0x65B7C0, 0x658EB0),
                        ("Constant", 0x51D900, 0x51EA90)],
                 data=[(0x265D3B0, 0x265B430), (0x265D0AC, 0x265B12C),
                       (0x2275610, 0x2273690), (0x335D70, 0x3365E0), (0x1EF6A00, 0x1EF4A80),
                       (0xA57C80, 0xA55C80), (0xA57CD0, 0xA55CD0),
                       (0xD38150, 0xD361D0), (0xD31F50, 0xD2FFD0)])


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
