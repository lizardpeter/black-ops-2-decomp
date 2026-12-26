"""Held weapons, heat, initial weapon raise, alternate modes and ammunition pools."""
import game_mp_script as script

METHODS = [
    ("PlayerCmd_hasWeapon", 0x26FF40, 0x26E950),
    ("PlayerCmd_giveMaxAmmo", 0x270BD0, 0x26F5E0),
    ("PlayerCmd_getFractionStartAmmo", 0x270D90, 0x26F7A0),
    ("PlayerCmd_SetWeaponHeatPercent", 0x271410, 0x26FE20),
    ("PlayerCmd_initialWeaponRaise", 0x274270, 0x272C80),
    ("PlayerCmd_SetWeaponAmmoStock", 0x27B400, 0x279F10),
    ("PlayerCmd_GetWeaponAmmoClip", 0x27B920, 0x27A430),
    ("PlayerCmd_GetWeaponAmmoStock", 0x27BA90, 0x27A5A0),
    ("PlayerCmd_AnyAmmoForWeaponModes", 0x27BE00, 0x27A910),
]
FUNCTIONS = script.functions(METHODS)


def main(exe):
    script.check(exe, METHODS, "game_mp_ammo_probe.cpp",
                 ["game_mp/g_client_script_cmd_mp_ammo_store.cpp", "bgame/bg_weapons_ammo_store.cpp", "bgame/bg_weapons_def.cpp"],
                 hooks=[("Format", 0x472000, 0x472CF0), ("Resolve", 0x655060, 0x652730),
                        ("Verify", 0x2CFEF0, 0x2CF590), ("Switch", 0x2700E0, 0x26EAF0),
                        ("AddAmmo", 0x293350, 0x291860), ("Clip", 0x651CD0, 0x64F4F0),
                        ("Pool", 0x651D50, 0x64F570), ("Size", 0x653380, 0x650BA0),
                        ("Limit", 0x652700, 0x64FF20), ("Count", 0x652D70, 0x650590),
                        ("Alt", 0x65B6C0, 0x658DB0)],
                 data=[(0x2275610, 0x2273690), (0x335D70, 0x3365E0),
                       (0x265D3B0, 0x265B430), (0x265D0AC, 0x265B12C)],
                 fakes=["BG_GetWeaponForAmmoClip", "BG_GetWeaponForAmmoPool", "BG_GetClipSize",
                        "BG_GetAmmoPlayerMax", "BG_WeaponAmmo"])


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
