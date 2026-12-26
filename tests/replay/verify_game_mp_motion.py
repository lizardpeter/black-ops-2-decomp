"""Script motion, weapon vectors, gravity, sentient velocity selection and rotated bounds."""
import game_mp_script as script

METHODS = [
    ("ScrCmd_GetPointInBounds", 0x2D2BD0, 0x2D23F0),
    ("ScrCmd_GetVelocity", 0x2D4DC0, 0x2D4620),
    ("GScr_ShootUp", 0x2DE980, 0x2DE240),
    ("GScr_GetWeaponForwardDir", 0x2E3EA0, 0x2E38A0),
    ("GScr_GetWeaponMuzzlePoint", 0x2E3F00, 0x2E3900),
    ("GScr_PredictGrenade", 0x2ED6F0, 0x2ED590),
    ("GScr_IsOnGround", 0x2F25C0, 0x2F25A0),
]
FUNCTIONS = script.functions(METHODS + [("G_GetEntityBoundsPoint", 0x307F70, 0x3082E0)])


def main(exe):
    script.check(exe, METHODS, "game_mp_motion_probe.cpp", ["game_mp/g_scr_main_mp_motion_store.cpp", "game_mp/g_utils_mp_store.cpp", "bgame/bg_weapons_def.cpp"],
                 hooks=[("Entity", 0x2C9460, 0x2C7690), ("PushVector", 0x51DA40, 0x51EBD0),
                        ("Calc", 0x3342E0, 0x3349D0), ("Predict", 0x2AF060, 0x2AD620),
                        ("Trajectory", 0x61F900, 0x61F160), ("Axis", 0x464D00, 0x4659F0)],
                 data=[(0x265D3B0, 0x265B430)])


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
