"""Challenge item locks, folded pregame method, loadout item refs and custom class root selection."""
import game_mp_script as script

METHODS = [
    ("GScr_IsItemPurchased", 0x2E7400, 0x2E6EF0),
    ("GScr_IsItemLocked", 0x2E74A0, 0x2E6F90),
    ("GScr_GetLoadoutItem", 0x2E8100, 0x2E7BD0),
    ("GScr_GetLoadoutItemRef", 0x2E8160, 0x2E7C30),
    ("GScr_GetLoadoutAllocation", 0x2E8C50, 0x2E8720),
    ("GScr_GetPregameClass", 0x2F0DC0, 0x2F0C60),
]
FUNCTIONS = script.functions(METHODS + [("Scr_GetCACRoot", 0x2E78A0, 0x2E73B0)])


def main(exe):
    script.check(exe, METHODS, "game_mp_classes_probe.cpp", ["game_mp/g_scr_main_mp_classes_store.cpp"],
                 hooks=[("Entity", 0x2C9460, 0x2C7690), ("Column", 0x635380, 0x634D50),
                        ("ItemIndex", 0x2E7C00, 0x2E76D0), ("Add", 0x51D7E0, 0x51E970),
                        ("Intern", 0x50ABE0, 0x50BD70), ("Setting", 0x3950E0, 0x395310),
                        ("Allocation", 0x63E270, 0x63BE30), ("Locked", 0x2BFC00, 0x2BE2A0)],
                 data=[(0x2FFE118, 0x2FFC198), (0x3ED9A14, 0x3ED7A94), (0x3ED8224, 0x3ED62A4),
                       (0x3F011E0, 0x3EFF260), (0x3F00500, 0x3EFE580), (0x3EC46F8, 0x3EC2778),
                       (0x25A1E68, 0x259FEE8), (0x25A1C00, 0x259FC80), (0x25A1C78, 0x259FCF8)])


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
