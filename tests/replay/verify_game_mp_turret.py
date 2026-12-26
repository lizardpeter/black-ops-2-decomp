"""Turret handles, aim limits, team state and control bits. Also check non-turret errors."""
import game_mp_script as script

METHODS = [
    ("GScr_SetTurretCarried", 0x2D17D0, 0x2D0E70),
    ("GScr_SetTurretMinimapVisible", 0x2D1860, 0x2D0F00),
    ("GScr_StartFiring", 0x2D5610, 0x2D4E70),
    ("GScr_StopFiring", 0x2D5690, 0x2D4EF0),
    ("GScr_StopShootTurret", 0x2D57C0, 0x2D5020),
    ("GScr_GetTurretOwner", 0x2D5960, 0x2D51C0),
    ("GScr_SetTargetEntity", 0x2D5A20, 0x2D5280),
    ("GScr_GetTurretArcLimits", 0x2D5B00, 0x2D5360),
    ("GScr_SetAiSpread", 0x2D5CE0, 0x2D5540),
    ("GScr_SetPlayerSpread", 0x2D5D60, 0x2D55C0),
    ("GScr_SetSuppressionTime", 0x2D5F00, 0x2D5760),
    ("GScr_ClearTargetEntity", 0x2D5F90, 0x2D57F0),
    ("GScr_SetTurretTeam", 0x2D6010, 0x2D5870),
    ("GScr_SetTurretIgnoreGoals", 0x2D60B0, 0x2D5910),
    ("GScr_MakeTurretUsable", 0x2D6140, 0x2D59A0),
    ("GScr_MakeTurretUnusable", 0x2D61D0, 0x2D5A30),
    ("GScr_GetTurretTarget", 0x2D6260, 0x2D5AC0),
    ("GScr_SetDefaultDropPitch", 0x2DB730, 0x2DB050),
    ("GScr_SetScanningPitch", 0x2DB790, 0x2DB0B0),
    ("GScr_SetRightArc", 0x2E44E0, 0x2E3EE0),
    ("GScr_SetLeftArc", 0x2E4540, 0x2E3F40),
    ("GScr_SetTopArc", 0x2E45A0, 0x2E3FA0),
    ("GScr_SetBottomArc", 0x2E4600, 0x2E4000),
]
FUNCTIONS = script.functions(METHODS)


def main(exe):
    script.check(exe, METHODS, "game_mp_turret_probe.cpp", ["game_mp/g_scr_main_mp_turret_store.cpp"],
                 hooks=[("Entity", 0x2C9460, 0x2C7690), ("Format", 0x472000, 0x472CF0),
                        ("MakeArray", 0x51DB20, 0x51ECB0), ("ArrayKey", 0x51DC60, 0x51EDF0),
                        ("EntityId", 0x5104B0, 0x511640), ("Object", 0x51D750, 0x51E8E0),
                        ("Handle", 0x258A60, 0x257520)],
                 data=[(0x1EF6A00, 0x1EF4A80), (0x2275610, 0x2273690), (0xA53D88, 0xA51D88)])


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
