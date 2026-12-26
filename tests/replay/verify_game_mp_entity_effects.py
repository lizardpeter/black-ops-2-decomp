"""Player status, animation checks, entity flags and trajectories in both Store executables."""
import game_mp_script as script

METHODS = [
    ("Scr_SetPlayerCollision", 0x2D2110, 0x2D1930),
    ("ScrCmd_GetMoveSpeedScale", 0x2D2210, 0x2D1A30),
    ("ScrCmd_GetCentroid", 0x2D2480, 0x2D1CA0),
    ("GScr_IsMartyrdomGrenade", 0x2D7430, 0x2D6C90),
    ("GScr_GetEntityNumber", 0x2D74A0, 0x2D6D00),
    ("GScr_GetEntityType", 0x2D7500, 0x2D6D60),
    ("GScr_EnableGrenadeTouchDamage", 0x2D7560, 0x2D6DC0),
    ("GScr_DisableGrenadeTouchDamage", 0x2D75C0, 0x2D6E20),
    ("GScr_EnableAimAssist", 0x2D7800, 0x2D7060),
    ("GScr_DisableAimAssist", 0x2D7870, 0x2D70D0),
    ("GScr_IsInSecondChance", 0x2DDB80, 0x2DD440),
    ("GScr_StartTanning", 0x2DE360, 0x2DDC20),
    ("GScr_StopBurning", 0x2DE450, 0x2DDD10),
    ("GScr_DepthOfPlayerInWater", 0x2DEB20, 0x2DE3E0),
    ("GScr_VisionSetLerpRatio", 0x2DFD90, 0x2DF650),
    ("GScr_StartPoisoning", 0x2E0120, 0x2DF9E0),
    ("GScr_StopPoisoning", 0x2E0180, 0x2DFA40),
    ("GScr_StartBinocs", 0x2E01E0, 0x2DFAA0),
    ("GScr_StopBinocs", 0x2E0240, 0x2DFB00),
    ("GScr_IsFlared", 0x2E02A0, 0x2DFB60),
    ("GScr_IsPoisoned", 0x2E0350, 0x2DFC10),
    ("GScr_StopShellShock", 0x2E3CC0, 0x2E36C0),
    ("GScr_GetEntnum", 0x2E3FF0, 0x2E39F0),
    ("GScr_SetPlayerCurrentStreak", 0x2E53D0, 0x2E4DD0),
    ("GScr_IsOnLadder", 0x2EAFF0, 0x2EADA0),
    ("GScr_IsOnSlide", 0x2EB080, 0x2EAE30),
    ("GScr_IsMantling", 0x2EB200, 0x2EB030),
    ("GScr_StartRagdoll", 0x2EB2E0, 0x2EB110),
    ("GScr_IsRagdoll", 0x2EB350, 0x2EB180),
    ("GScr_SetMovingPlatformEnabled", 0x2F2150, 0x2F2000),
    ("GScr_SetEntityAnimRate", 0x2F3A30, 0x2F3BB0),
    ("GScr_GetEntityAnimRate", 0x2F3A90, 0x2F3C40),
    ("GScr_IsZBarrier", 0x2F3AF0, 0x2F3CD0),
]
FUNCTIONS = script.functions(METHODS)


def main(exe):
    script.check(exe, METHODS, "game_mp_entity_effects_probe.cpp", ["game_mp/g_scr_main_mp_entity_effects_store.cpp"],
                 hooks=[("Entity", 0x2C9460, 0x2C7690), ("Player", 0x2C94C0, 0x2C76F0),
                        ("Centroid", 0x307E60, 0x3081D0), ("AddVector", 0x51DA40, 0x51EBD0)],
                 data=[(0x1EF6A00, 0x1EF4A80), (0, 0xA55690)])  # scr_const and Zombies animation rates


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
