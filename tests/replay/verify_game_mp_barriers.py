"""Zombie barrier queries and mutations with valid and invalid boards, entities and state names."""
import game_mp_script as script

METHODS = [
    ("GScr_GetNumZBarrierPieces", 0x2F3B60, 0x2F3D40),
    ("GScr_GetZBarrierPieceState", 0x2F3CE0, 0x2F3EC0),
    ("GScr_IsZBarrierOpen", 0x2F3F70, 0x2F4150),
    ("GScr_IsZBarrierClosed", 0x2F4090, 0x2F4270),
    ("GScr_HideZBarrierPiece", 0x2F4300, 0x2F44E0),
    ("GScr_ShowZBarrierPiece", 0x2F43B0, 0x2F4590),
    ("GScr_ZBarrierPieceUseDefaultModel", 0x2F4460, 0x2F4640),
    ("GScr_ZBarrierPieceUseAlternateModel", 0x2F4510, 0x2F46F0),
    ("GScr_ZBarrierPieceUseBoxRiseLogic", 0x2F45C0, 0x2F47A0),
    ("GScr_ZBarrierPieceUseUpgradedModel", 0x2F4670, 0x2F4850),
    ("GScr_GetUpgradedPieceNumLives", 0x2F4720, 0x2F4900),
    ("GScr_GetZBarrierPieceIndicesInState", 0x2F4820, 0x2F4A00),
    ("GScr_GetZBarrierPieceAnimState", 0x2F4BE0, 0x2F4DC0),
    ("GScr_GetZBarrierPieceAnimSubState", 0x2F4CA0, 0x2F4E80),
    ("GScr_ZBarrierSupportsZombieTaunts", 0x2F4D60, 0x2F4F40),
    ("GScr_ZBarrierSupportsZombieReachThroughAttacks", 0x2F4E60, 0x2F5040),
    ("GScr_GetZBarrierTauntAnimState", 0x2F4F60, 0x2F5140),
    ("GScr_GetZBarrierReachThroughAttackAnimState", 0x2F5010, 0x2F51F0),
    ("GScr_GetZBarrierNumAttackSlots", 0x2F50C0, 0x2F52A0),
    ("GScr_GetZBarrierAttackSlotHorzOffset", 0x2F51B0, 0x2F5390),
    ("GScr_GetZBarrierPieceIndex", 0x2F3C50, 0x2F3E30),
]
FUNCTIONS = script.functions(METHODS)


def main(exe):
    script.check(exe, METHODS, "game_mp_barriers_probe.cpp", ["game_mp/g_scr_main_mp_barriers_store.cpp"],
                 hooks=[("Format", 0x472000, 0x472CF0), ("Lower", 0x51CE90, 0x51E020),
                        ("AddString", 0x51D900, 0x51EA90), ("MakeArray", 0x51DB20, 0x51ECB0),
                        ("Append", 0x51DBA0, 0x51ED30)],
                 data=[(0x1EF6A00, 0x1EF4A80)])


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
