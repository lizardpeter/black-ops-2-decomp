"""Turret shooting, targeting, packed owner fields and custom or timed missile detonation."""
import game_mp_script as script

METHODS = [
    ("GScr_ShootTurret", 0x2D5710, 0x2D4F70),
    ("GScr_MissileSetTarget", 0x2D7620, 0x2D6E80),
    ("GScr_IsFiringTurret", 0x2DE7B0, 0x2DE070),
    ("GScr_IsTurretLockedOn", 0x2DE880, 0x2DE140),
    ("GScr_ResetMissileDetonationTime", 0x2EB820, 0x2EB650),
    ("GScr_SetOwner", 0x2EB9C0, 0x2EB7F0),
    ("GScr_SetTurretOwner", 0x2EBC30, 0x2EBA60),
]
FUNCTIONS = script.functions(METHODS)


def main(exe):
    script.check(exe, METHODS, "game_mp_targeting_probe.cpp", ["game_mp/g_scr_main_mp_targeting_store.cpp", "bgame/bg_weapons_def.cpp"],
                 hooks=[("Entity", 0x2C9460, 0x2C7690), ("Format", 0x472000, 0x472CF0),
                        ("Shoot", 0x344120, 0x344C30), ("Handle", 0x258A60, 0x257520)],
                 data=[(0x1EF6A00, 0x1EF4A80), (0x2275610, 0x2273690), (0x265D3B0, 0x265B430)])


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
