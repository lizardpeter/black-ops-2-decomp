"""Reliable and optional client commands, local sound spectators, and the riot shield failure event."""
import game_mp_script as script

METHODS = [
    ("PlayerCmd_CameraActivate", 0x271BE0, 0x2705F0),
    ("PlayerCmd_CloseMenu", 0x27AED0, 0x2799E0),
    ("PlayerCmd_CloseInGameMenu", 0x27AFD0, 0x279AE0),
    ("PlayerCmd_PlayClientAirstrike", 0x27E600, 0x27C9B0),
    ("PlayerCmd_PlayClientNapalm", 0x27E7E0, 0x27CB90),
    ("ScrCmd_PlayLocalSound", 0x27F480, 0x27D830),
    ("ScrCmd_StopLocalSound", 0x27F640, 0x27D9F0),
    ("PlayerCmd_SetRiotshieldFailHint", 0x284900, 0x282F40),
]
FUNCTIONS = script.functions(METHODS)


def main(exe):
    script.check(exe, METHODS, "game_mp_messages_probe.cpp", ["game_mp/g_client_script_cmd_mp_messages_store.cpp"],
                 hooks=[("Format", 0x472000, 0x472CF0), ("Print", 0x210F50, 0x212AF0),
                        ("Alias", 0x571700, 0x572A60), ("Send", 0x3D6610, 0x3D6820),
                        ("GameSend", 0x3D0C50, 0x3D0C70)],
                 data=[(0x1F04878, 0x1F028F8), (0x1D05938, 0x1D039B8), (0x2FFE118, 0x2FFC198),
                       (0x2275610, 0x2273690)])


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
