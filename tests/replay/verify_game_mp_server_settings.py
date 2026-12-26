"""Server configuration, announcements, level and script asset queries."""
import game_mp_script as script

METHODS = [
    ("Scr_SetCullDist", 0x2E2AD0, 0x2E24D0),
    ("Scr_VisionSetNaked", 0x2E2B10, 0x2E2510),
    ("Scr_VisionSetNight", 0x2E2BD0, 0x2E25D0),
    ("Scr_VisionSetLastStand", 0x2E2C90, 0x2E2690),
    ("GScr_Announcement", 0x2E2FF0, 0x2E29F0),
    ("GScr_ClientAnnouncement", 0x2E3060, 0x2E2A60),
    ("GScr_AllClientsPrint", 0x2E63E0, 0x2E5DE0),
    ("GScr_MapExists", 0x2E6440, 0x2E5E40),
    ("GScr_IsValidGameType", 0x2E6500, 0x2E5F00),
    ("GScr_ClientPrint", 0x2E67B0, 0x2E61B0),
    ("GScr_SetGameEndTime", 0x2E9E00, 0x2E98D0),
    ("GScr_PrecacheAnimStateDef", 0x2F12D0, 0x2F1170),
    ("GScr_GetClientFieldVersion", 0x2F1F60, 0x2F1E00),
]
FUNCTIONS = script.functions(METHODS)


def main(exe):
    script.check(exe, METHODS, "game_mp_server_settings_probe.cpp", ["game_mp/g_scr_main_mp_server_settings_store.cpp"],
                 hooks=[("Format", 0x472000, 0x472CF0), ("Config", 0x3D2300, 0x3D23B0),
                        ("Send", 0x3D6610, 0x3D6820), ("SendOne", 0x3D0C50, 0x3D0C70),
                        ("Construct", 0x2CFA60, 0x2CF100), ("EndTime", 0x3D0CF0, 0x3D0D10),
                        ("Map", 0x3D1900, 0x3D1920), ("GameType", 0x2F5BD0, 0x2F5DB0),
                        ("Tree", 0x51CB90, 0x51DD20), ("Precache", 0xB03B0, 0xB0300),
                        ("Version", 0xB2650, 0xB2A90)],
                 data=[(0x2275610, 0x2273690)])  # scrMemTreePub


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
