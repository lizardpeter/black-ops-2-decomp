"""Entity script methods with and without a player, for vehicles and ordinary entities."""
import ctypes as C
from pathlib import Path

import replay

METHODS = [
    ("ScrCmd_SetVisibleToAll", 0x2D2600, 0x2D1E20),
    ("ScrCmd_SetForceNoCull", 0x2D2620, 0x2D1E40),
    ("ScrCmd_RemoveForceNoCull", 0x2D2640, 0x2D1E60),
    ("ScrCmd_SetInvisibleToAll", 0x2D2660, 0x2D1E80),
    ("ScrCmd_AllowTacticalInsertion", 0x2D2A20, 0x2D2240),
    ("ScrCmd_AllowBotTargetting", 0x2D2A60, 0x2D2280),
    ("ScrCmd_GetOrigin", 0x2D2AE0, 0x2D2300),
    ("ScrCmd_GetAngles", 0x2D2B30, 0x2D2350),
    ("ScrCmd_GetMins", 0x2D2B50, 0x2D2370),
    ("ScrCmd_GetMaxs", 0x2D2B70, 0x2D2390),
    ("ScrCmd_GetAbsMins", 0x2D2B90, 0x2D23B0),
    ("ScrCmd_GetAbsMaxs", 0x2D2BB0, 0x2D23D0),
    ("ScrCmd_GetEyeApprox", 0x2D2CE0, 0x2D2500),
    ("ScrCmd_SetMaxHealth", 0x2D4920, 0x2D4180),
    ("ScrCmd_MakeUnusable", 0x2D5340, 0x2D4BA0),
    ("ScrCmd_Show", 0x2D5370, 0x2D4BD0),
    ("ScrCmd_Ghost", 0x2D53F0, 0x2D4C50),
    ("ScrCmd_GhostInDemo", 0x2D5420, 0x2D4C80),
    ("ScrCmd_ShowInDemo", 0x2D5450, 0x2D4CB0),
    ("ScrCmd_LaserOn", 0x2D5480, 0x2D4CE0),
    ("ScrCmd_LaserOff", 0x2D54A0, 0x2D4D00),
    ("GScr_SetHintLowPriority", 0x2D70C0, 0x2D6920),
]
# Table column, GetEntity, Scr_GetInt and Scr_AddVector.
TARGETS = {"t6mp_msstore": (1, 0x2C9460, 0x51C9A0, 0x51DA40), "t6zm_msstore": (2, 0x2C7690, 0x51DB30, 0x51EBD0)}
FUNCTIONS = [(build, f"{0x140000000 + row[args[0]]:X}", row[0])
             for build, args in TARGETS.items() for row in METHODS]


def main(exe):
    build = Path(exe).stem
    column, *hooks = TARGETS[build]
    defines = ("T6_STORE", "T6_STORE_ZM") if build == "t6zm_msstore" else ("T6_STORE",)
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as image:
        lib = replay.build("game_mp_entity_probe.cpp", tmp, ["game_mp/g_scr_main_mp_entity_store.cpp"], defines)
        for addr, hook in zip(hooks, (lib.Entity, lib.Integer, lib.Vector)):
            replay.hook(image, addr, C.cast(hook, C.c_void_p).value)
        lib.CheckEntity.argtypes = [C.c_void_p, C.POINTER(C.c_uint)]
        rvas = (C.c_uint * len(METHODS))(*(row[column] for row in METHODS))
        result = lib.CheckEntity(image.addr, rvas)
        assert not result, (build, METHODS[result - 1][0])


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
