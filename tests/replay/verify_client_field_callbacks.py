"""Replay integer and float client-field callbacks, including the code and script argument streams."""
import ctypes as C
from pathlib import Path

import replay

NAMES = ["BG_AddClientfieldCallbackEvent", "BG_AddClientfieldCallbackEvent",
         "BG_ExecuteClientFieldCallbacks", "BG_ProcessClientFieldSet"]
# Functions, primaryLocalClient, scrMemTreePub and Com_Error.
RVAS = {"t6mp_msstore": (0xB30B0, 0xB3240, 0xB33E0, 0xB3860, 0xA53D88, 0x2275610, 0x39AEB0),
        "t6zm_msstore": (0xB34F0, 0xB3680, 0xB3820, 0xB3CA0, 0xA51D88, 0x2273690, 0x39B150)}
FUNCTIONS = [(build, f"{0x140000000 + va:X}", name)
             for build, rvas in RVAS.items() for va, name in zip(rvas, NAMES)]


def main(exe):
    build = Path(exe).stem
    rvas = RVAS[build]
    defines = ("T6_STORE", "T6_STORE_ZM") if build == "t6zm_msstore" else ("T6_STORE",)
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as image:
        lib = replay.build("client_field_callbacks_probe.cpp", tmp, ["bgame/bg_clientfield_callbacks_store.cpp"], defines)
        replay.hook(image, rvas[6], C.cast(lib.Error, C.c_void_p).value)
        lib.CheckCallbacks.argtypes = [C.c_void_p, C.POINTER(C.c_uint)]
        result = lib.CheckCallbacks(image.addr, (C.c_uint * len(rvas))(*rvas))
        assert not result, (build, result)


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
