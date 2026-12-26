"""Chat, host and voice activity queries, custom class lookup, slick surfaces and suicide."""
import game_mp_script as script

METHODS = [
    ("PlayerCmd_calcPlayerOptions", 0x26CF40, 0x26B950),
    ("PlayerCmd_Suicide", 0x279350, 0x277E60),
    ("PlayerCmd_IsTalking", 0x27E9C0, 0x27CD70),
    ("PlayerCmd_SayAll", 0x27F800, 0x27DBB0),
    ("PlayerCmd_SayTeam", 0x27F8D0, 0x27DC80),
    ("PlayerCmd_ForceSlick", 0x27FF80, 0x27E330),
    ("PlayerCmd_IsHost", 0x280870, 0x27EC20),
    ("PlayerCmd_IsHostForBots", 0x2809B0, 0x27ED60),
    ("PlayerCmd_GetSnapshotAckIndex", 0x284AF0, 0x283130),
]
FUNCTIONS = script.functions(METHODS)


def main(exe):
    script.check(exe, METHODS, "game_mp_player_session_probe.cpp", ["game_mp/g_client_script_cmd_mp_player_session_store.cpp"],
                 hooks=[("Format", 0x472000, 0x472CF0), ("Construct", 0x2CFA60, 0x2CF100),
                        ("Say", 0x287080, 0x2856B0), ("Death", 0x287E40, 0x286470),
                        ("Host", 0x58D940, 0x58EB20), ("Root", 0x2E78A0, 0x2E73B0)],
                 data=[(0x3044BC0, 0x3042C40), (0x2FFD580, 0x2FFB600)])


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
