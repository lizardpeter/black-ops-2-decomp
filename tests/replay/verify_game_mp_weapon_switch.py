"""Switching and removing held weapons, including test clients and both supporting functions."""
import game_mp_script as script

METHODS = [
    ("PlayerCmd_takeWeapon", 0x26E9A0, 0x26D3B0),
    ("PlayerCmd_takeAllWeapons", 0x26EAA0, 0x26D4B0),
    ("PlayerCmd_switchToWeapon", 0x2702E0, 0x26ECF0),
    ("PlayerCmd_switchToWeaponImmediate", 0x270390, 0x26EDA0),
    ("PlayerCmd_setEverHadWeaponAll", 0x274410, 0x272E20),
]
# Both implementations call the actual helpers through their script wrappers.
FUNCTIONS = script.functions(METHODS + [
    ("BG_SetEverHadAllPlayerHeldWeapons", 0x26C100, 0x26AB40),
    ("Player_SwitchToWeapon", 0x2700E0, 0x26EAF0),
])


def main(exe):
    script.check(exe, METHODS, "game_mp_weapon_switch_probe.cpp", ["game_mp/g_client_script_cmd_mp_weapon_switch_store.cpp"],
                 hooks=[("Format", 0x472000, 0x472CF0), ("Resolve", 0x655060, 0x652730),
                        ("Verify", 0x2CFEF0, 0x2CF590), ("Select", 0x335EB0, 0x336720),
                        ("Take", 0x644C50, 0x6427F0)],
                 data=[(0x2275610, 0x2273690), (0x335D70, 0x3365E0), (0x2FFD580, 0x2FFB600)])


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
