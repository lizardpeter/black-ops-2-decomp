"""Team score and equipment, match timers, player counts, and vote script commands."""
import game_mp_script as script

METHODS = [
    ("GScr_WorldEntNumber", 0x2D9110, 0x2D8970),
    ("GScr_getStartTime", 0x2D98C0, 0x2D91E0),
    ("GScr_SetPlayerIgnoreRadiusDamage", 0x2DF5B0, 0x2DEE70),
    ("GScr_IsPlayerNumber", 0x2E2D50, 0x2E2750),
    ("GScr_GetTeamScore", 0x2E3120, 0x2E2B20),
    ("GScr_SetTeamHasMeat", 0x2E3200, 0x2E2C00),
    ("GScr_GetTeamPlayersAlive", 0x2E33A0, 0x2E2DA0),
    ("GScr_SetRoundsPlayed", 0x2E5670, 0x2E5070),
    ("GScr_SetVoteString", 0x2E65C0, 0x2E5FC0),
    ("GScr_SetVoteTime", 0x2E6660, 0x2E6060),
    ("GScr_SetVoteYesCount", 0x2E66D0, 0x2E60D0),
    ("GScr_SetVoteNoCount", 0x2E6720, 0x2E6120),
    ("GScr_SetTeamSpyplane", 0x2EA1E0, 0x2E9CB0),
    ("GScr_GetTeamSpyplane", 0x2EA210, 0x2E9CE0),
    ("GScr_SetTeamSatellite", 0x2EA280, 0x2E9D50),
    ("GScr_GetTeamSatellite", 0x2EA2B0, 0x2E9D80),
    ("GScr_GetAITriggerFlags", 0x2ECA90, 0x2EC930),
    ("GScr_GetVehicleTriggerFlags", 0x2ECC40, 0x2ECAE0),
    ("GScr_GetMaxVehicles", 0x2ECCF0, 0x2ECB90),
    ("GScr_SetHostMigrationStatus", 0x2F1270, 0x2F1110),
]
FUNCTIONS = script.functions(METHODS)


def main(exe):
    script.check(exe, METHODS, "game_mp_match_probe.cpp", ["game_mp/g_scr_main_mp_match_store.cpp"],
                 hooks=[("Format", 0x472000, 0x472CF0), ("Config", 0x3D2300, 0x3D23B0)],
                 data=[(0x1F04878, 0x1F028F8), (0x2275610, 0x2273690)])  # com_maxclients, scrMemTreePub


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
