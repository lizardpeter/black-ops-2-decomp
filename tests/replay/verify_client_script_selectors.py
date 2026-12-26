"""Verify the selectors and entity references passed by client dvar and location script methods."""
import ctypes as C
from pathlib import Path

import replay

METHODS = [
    ("PlayerCmd_SetClientAimLockonPitchStrength", 0x27DF30, 0x27C2E0),
    ("PlayerCmd_SetClientAmmoCounterHide", 0x27DF40, 0x27C2F0),
    ("PlayerCmd_SetClientCGObjectiveText", 0x27DF50, 0x27C300),
    ("PlayerCmd_SetClientCompass", 0x27DF60, 0x27C310),
    ("PlayerCmd_SetClientDrawTalk", 0x27DF70, 0x27C320),
    ("PlayerCmd_SetClientFOV", 0x27DF80, 0x27C330),
    ("PlayerCmd_SetClientHUDHardcore", 0x27DF90, 0x27C340),
    ("PlayerCmd_SetClientPlayerSprintTime", 0x27DFA0, 0x27C350),
    ("PlayerCmd_SetClientMiniScoreboardHide", 0x27DFB0, 0x27C360),
    ("PlayerCmd_SetClientNumLives", 0x27DFC0, 0x27C370),
    ("PlayerCmd_SetClientPlayerPushAmount", 0x27DFD0, 0x27C380),
    ("PlayerCmd_SetClientScriptMainMenu", 0x27DFE0, 0x27C390),
    ("PlayerCmd_SetClientThirdPersonAngle", 0x27DFF0, 0x27C3A0),
    ("PlayerCmd_BeginLocationSelection", 0x2812D0, 0x27F680),
    ("PlayerCmd_BeginLocationAirstrikeSelection", 0x2812E0, 0x27F690),
    ("PlayerCmd_BeginLocationMortarSelection", 0x2812F0, 0x27F6A0),
    ("PlayerCmd_BeginLocationArtillerySelection", 0x281300, 0x27F6B0),
    ("PlayerCmd_BeginLocationComlinkSelection", 0x281310, 0x27F6C0),
    ("PlayerCmd_BeginLocationNapalmSelection", 0x281320, 0x27F6D0),
]
TARGETS = {"t6mp_msstore": (1, 0x27DD90, 0x280F60), "t6zm_msstore": (2, 0x27C140, 0x27F310)}
FUNCTIONS = [(build, f"{0x140000000 + row[args[0]]:X}", row[0])
             for build, args in TARGETS.items() for row in METHODS]


def main(exe):
    build = Path(exe).stem
    column, set_dvar, select = TARGETS[build]
    defines = ("T6_STORE", "T6_STORE_ZM") if build == "t6zm_msstore" else ("T6_STORE",)
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as image:
        lib = replay.build("client_script_selectors_probe.cpp", tmp, ["game_mp/g_client_script_selectors_store.cpp"], defines)
        replay.hook(image, set_dvar, C.cast(lib.SetDvar, C.c_void_p).value)
        replay.hook(image, select, C.cast(lib.Select, C.c_void_p).value)
        lib.CheckDispatch.argtypes = [C.c_void_p, C.POINTER(C.c_uint)]
        rvas = (C.c_uint * len(METHODS))(*(row[column] for row in METHODS))
        result = lib.CheckDispatch(image.addr, rvas)
        assert not result, (build, METHODS[result - 1][0])


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
