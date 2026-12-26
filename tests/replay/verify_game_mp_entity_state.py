"""Player and nonplayer entity state, visibility masks, client flags, linked entities and health."""
import game_mp_script as script

METHODS = [
    ("ScrCmd_SetVisibleToPlayer", 0x2D24B0, 0x2D1CD0),
    ("ScrCmd_SetInvisibleToPlayer", 0x2D2540, 0x2D1D60),
    ("ScrCmd_SetVisibleToTeam", 0x2D2680, 0x2D1EA0),
    ("ScrCmd_SetVisibleToAllExceptTeam", 0x2D2750, 0x2D1F70),
    ("ScrCmd_GetLinkedEnt", 0x2D2AA0, 0x2D22C0),
    ("ScrCmd_GetNormalHealth", 0x2D4710, 0x2D3F70),
    ("ScrCmd_SetNormalHealth", 0x2D4810, 0x2D4070),
    ("GScr_SetCameraSpikeActive", 0x2D51B0, 0x2D4A10),
    ("ScrCmd_SetContents", 0x2D5580, 0x2D4DE0),
    ("ScrCmd_GetStance", 0x2D6750, 0x2D5FB0),
    ("GScr_DepthInWater", 0x2DEA80, 0x2DE340),
    ("GScr_SetEntityWeapon", 0x2EBAA0, 0x2EB8D0),
    ("GScr_SetClientFlag", 0x2F20C0, 0x2F1F70),
    ("GScr_GetClientFlag", 0x2F2170, 0x2F2020),
    ("GScr_GetGroundEnt", 0x2F2700, 0x2F26E0),
]
FUNCTIONS = script.functions(METHODS)


def main(exe):
    script.check(exe, METHODS, "game_mp_entity_state_probe.cpp", ["game_mp/g_scr_main_mp_entity_state_store.cpp", "bgame/bg_weapons_def.cpp"],
                 hooks=[("Entity", 0x2C9460, 0x2C7690), ("Format", 0x472000, 0x472CF0),
                        ("EntityId", 0x5104B0, 0x511640), ("Object", 0x51D750, 0x51E8E0),
                        ("Link", 0x3E1E30, 0x3E1FA0), ("Constant", 0x51D900, 0x51EA90),
                        ("Find", 0x654E30, 0x652500), ("Send", 0x3D0C50, 0x3D0C70),
                        ("Water", 0x38BAD0, 0x38BEA0)],
                 data=[(0x1F04878, 0x1F028F8), (0x1EF6A00, 0x1EF4A80), (0xA53D88, 0xA51D88),
                       (0x2275610, 0x2273690), (0x265D3B0, 0x265B430)])


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
