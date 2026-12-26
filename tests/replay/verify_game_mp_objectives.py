"""Objective updates for every slot, including invalid indices, references, and non-player arguments."""
import game_mp_script as script

METHODS = [
    ("Scr_Objective_Delete", 0x2D7E40, 0x2D76A0),
    ("Scr_Objective_Position", 0x2D81C0, 0x2D7A20),
    ("Scr_Objective_OnEntity", 0x2D82A0, 0x2D7B00),
    ("Scr_Objective_ClearEntity", 0x2D83A0, 0x2D7C00),
    ("Scr_Objective_SetVisibleToPlayer", 0x2D8440, 0x2D7CA0),
    ("Scr_Objective_SetInvisibleToPlayer", 0x2D8550, 0x2D7DB0),
    ("Scr_Objective_SetVisibleToAll", 0x2D8620, 0x2D7E80),
    ("Scr_Objective_SetInvisibleToAll", 0x2D8690, 0x2D7EF0),
    ("Scr_Objective_SetPlayerUsing", 0x2D8700, 0x2D7F60),
    ("Scr_Objective_ClearPlayerUsing", 0x2D8810, 0x2D8070),
    ("Scr_Objective_ClearAllUsing", 0x2D88F0, 0x2D8150),
    ("Scr_Objective_SetProgress", 0x2D8960, 0x2D81C0),
    ("Scr_Objective_SetGamemodeFlags", 0x2D8A00, 0x2D8260),
    ("Scr_Objective_GetGamemodeFlags", 0x2D8A70, 0x2D82D0),
    ("GScr_Objective_Team", 0x2D8C90, 0x2D84F0),
    ("GScr_Objective_VisibleTeams", 0x2D8D00, 0x2D8560),
]
FUNCTIONS = script.functions(METHODS)


def main(exe):
    script.check(exe, METHODS, "game_mp_objectives_probe.cpp", ["game_mp/g_scr_main_mp_objectives_store.cpp"],
                 hooks=[("Format", 0x472000, 0x472CF0)])


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
