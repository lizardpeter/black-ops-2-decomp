"""Weapon world models, item groups and attachment names in the Store script VM."""
import game_mp_script as script

METHODS = [
    ("Scr_GetWeaponStowedModel", 0x2D02B0, 0x2CF950),
    ("Scr_GetWeaponModel", 0x2D03B0, 0x2CFA50),
    ("GScr_GetRefFromItemIndex", 0x2E7540, 0x2E7030),
    ("GScr_GetItemGroupFromItemIndex", 0x2E75D0, 0x2E70C0),
    ("GScr_GetItemAttachment", 0x2E8EE0, 0x2E89B0),
    ("GScr_GetDefaultClassSlot", 0x2E9060, 0x2E8B30),
]
FUNCTIONS = script.functions(METHODS)


def main(exe):
    script.check(exe, METHODS, "game_mp_items_probe.cpp", ["game_mp/g_scr_main_mp_items_store.cpp", "bgame/bg_weapons_def.cpp"],
                 hooks=[("Resolve", 0x655060, 0x652730), ("Column", 0x635380, 0x634D50),
                        ("DefaultSlot", 0x63D3A0, 0x63B290), ("Add", 0x51D7E0, 0x51E970),
                        ("Intern", 0x50ABE0, 0x50BD70)],
                 data=[(0x2275610, 0x2273690), (0x335D70, 0x3365E0),
                       (0x265D3B0, 0x265B430), (0x43B2110, 0x43B0190),
                       (0xD2E7B0, 0xD2C830), (0xD31F50, 0xD2FFD0)])


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
