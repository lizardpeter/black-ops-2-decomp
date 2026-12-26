"""Hint configstring lookup and allocation for multiplayer and Zombies."""
import ctypes as C
from pathlib import Path

import replay

# Lookup, setter, sv, scrMemTreePub.
RVAS = {"t6mp_msstore": (0x2D6B30, 0x3D2300, 0x210A6C0, 0x2275610),
        "t6zm_msstore": (0x2D6390, 0x3D23B0, 0x2108740, 0x2273690)}
FUNCTIONS = [(build, f"{0x140000000 + rvas[0]:X}", "G_GetHintStringIndex") for build, rvas in RVAS.items()]


def main(exe):
    build = Path(exe).stem
    lookup, setter, sv, tree = RVAS[build]
    defines = ("T6_STORE", "T6_STORE_ZM") if build == "t6zm_msstore" else ("T6_STORE",)
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as image:
        sources = ["game_mp/g_scr_main_mp_setup_store.cpp"]
        lib = replay.build("hint_strings_probe.cpp", tmp, sources, defines)
        replay.hook(image, setter, C.cast(lib.SetHint, C.c_void_p).value)
        lib.CheckHints.argtypes = [C.c_void_p] * 3
        result = lib.CheckHints(image.addr + lookup, image.addr + sv, image.addr + tree)
        assert result == 0, (build, result - 1)


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
