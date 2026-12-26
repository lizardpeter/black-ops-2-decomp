"""Weapon ownership queries and both list filters. Run the actual name formatting code."""
import game_mp_script as script

METHODS = [
    ("PlayerCmd_getCurrentWeapon", 0x26EC40, 0x26D650),
    ("PlayerCmd_getCurrentWeaponAltWeapon", 0x26ED90, 0x26D7A0),
    ("PlayerCmd_getCurrentWeaponSpinLerp", 0x26F0D0, 0x26DAE0),
    ("PlayerCmd_getCurrentOffhand", 0x26FA40, 0x26E450),
    ("PlayerCmd_GetInventoryWeapon", 0x2817C0, 0x27FB70),
    ("PlayerCmd_GetWeaponsList", 0x281A30, 0x27FDE0),
    ("PlayerCmd_GetWeaponsListPrimaries", 0x281BA0, 0x27FF50),
]
FUNCTIONS = script.functions(METHODS)


def main(exe):
    script.check(exe, METHODS, "game_mp_weapon_list_probe.cpp",
                 ["game_mp/g_client_script_cmd_mp_weapon_list_store.cpp", "bgame/bg_weapons_def.cpp", "bgame/bg_weapons_name_store.cpp",
                  "bgame/bg_weapons_attachment_store.cpp"],
                 hooks=[("Format", 0x472000, 0x472CF0), ("Intern", 0x50ABE0, 0x50BD70),
                        ("Add", 0x51D7E0, 0x51E970), ("Start", 0x51DB20, 0x51ECB0),
                        ("Append", 0x51DBA0, 0x51ED30), ("Dual", 0x65A370, 0x657A60),
                        ("Alt", 0x65B6C0, 0x658DB0)],
                 data=[(0x265D3B0, 0x265B430)])


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
