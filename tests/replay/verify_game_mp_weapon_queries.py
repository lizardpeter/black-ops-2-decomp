"""Named, missing and packed weapon queries. Compare lookup and verification, error paths and typed results."""
import game_mp_script as script

METHODS = [
    ("GScr_WeaponClipSize", 0x2DA1D0, 0x2D9AF0),
    ("GScr_WeaponIsSemiAuto", 0x2DA330, 0x2D9C50),
    ("GScr_WeaponIsBoltAction", 0x2DA3F0, 0x2D9D10),
    ("GScr_WeaponIsGasWeapon", 0x2DA4B0, 0x2D9DD0),
    ("GScr_WeaponStartAmmo", 0x2DA8C0, 0x2DA1E0),
    ("GScr_WeaponMaxAmmo", 0x2DA990, 0x2DA2B0),
    ("GScr_WeaponAttachmentCount", 0x2DAE10, 0x2DA730),
    ("GScr_WeaponIsDualWield", 0x2DB250, 0x2DAB70),
    ("GScr_GetWeaponIndexFromName", 0x2DB420, 0x2DAD40),
    ("GScr_GetWeaponFireSound", 0x2DB4B0, 0x2DADD0),
    ("GScr_GetWeaponFireSoundPlayer", 0x2DB500, 0x2DAE20),
    ("GScr_GetWeaponPickupSound", 0x2DB550, 0x2DAE70),
    ("GScr_GetWeaponPickupSoundPlayer", 0x2DB5A0, 0x2DAEC0),
    ("GScr_WeaponFireTime", 0x2DB7F0, 0x2DB110),
    ("GScr_WeaponReloadTime", 0x2DB8E0, 0x2DB200),
    ("GScr_WeaponBlocksProne", 0x2DB9F0, 0x2DB310),
    ("GScr_IsWeaponClipOnly", 0x2DBBC0, 0x2DB4E0),
    ("GScr_IsWeaponDetonationTimed", 0x2DBCB0, 0x2DB5D0),
    ("GScr_GetWeaponMinDamageRange", 0x2F0310, 0x2F01B0),
    ("GScr_GetWeaponMaxDamageRange", 0x2F0420, 0x2F02C0),
    ("GScr_GetWeaponMinDamage", 0x2F0530, 0x2F03D0),
    ("GScr_GetWeaponMaxDamage", 0x2F0630, 0x2F04D0),
    ("GScr_GetWeaponFuseTime", 0x2F0730, 0x2F05D0),
    ("GScr_GetWeaponExplosionRadius", 0x2F0830, 0x2F06D0),
    ("GScr_IsWeaponDisallowedAtMatchStart", 0x2F0920, 0x2F07C0),
    ("GScr_IsWeaponSpecificUse", 0x2F0A10, 0x2F08B0),
    ("GScr_IsWeaponEquipment", 0x2F0B00, 0x2F09A0),
    ("GScr_IsWeaponPrimary", 0x2F0BF0, 0x2F0A90),
    ("GScr_IsWeaponScopeOverlay", 0x2F0CE0, 0x2F0B80),
]
FUNCTIONS = script.functions(METHODS)


def main(exe):
    script.check(exe, METHODS, "game_mp_weapon_queries_probe.cpp",
                 ["game_mp/g_scr_main_mp_weapon_queries_store.cpp", "bgame/bg_weapons_def.cpp"],
                 hooks=[("Resolve", 0x655060, 0x652730), ("Verify", 0x2CFEF0, 0x2CF590),
                        ("AddString", 0x51D7E0, 0x51E970), ("Format", 0x472000, 0x472CF0),
                        ("ClipSize", 0x653380, 0x650BA0), ("FireType", 0x65BB40, 0x659230),
                        ("DualWield", 0x65A370, 0x657A60), ("FireTime", 0x65B1E0, 0x6588D0),
                        ("ReloadAddTime", 0x65B450, 0x658B40), ("Overlay", 0x65C6F0, 0x659DE0),
                        ("RangeScale", 0x65BFD0, 0x6596C0)],
                 data=[(0x265D3B0, 0x265B430), (0x2275610, 0x2273690), (0x335D70, 0x3365E0)])


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
