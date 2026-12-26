"""Client field lookup, script string lifetime, registration filtering and shutdown."""
import ctypes as C
from pathlib import Path

import replay

NAMES = ["BG_GetClientField", "BG_GetClientFieldSetFromSetName", "BG_GetClientFieldSetName",
         "BG_GetClientFieldVersion", "BG_RemoveDiscardedClientFields", "BG_ShutdownClientFields"]
RVAS = {"t6mp_msstore": (0xB2A50, 0xB1D30, 0xB22E0, 0xB2650, 0xB24C0, 0xB1B40),
        "t6zm_msstore": (0xB2E90, 0xB2170, 0xB2720, 0xB2A90, 0xB2900, 0xB1F80)}
# SL_GetStringOfSize, SL_FreeString, memset, scrMemTreePub and level_bgs.
DATA = {"t6mp_msstore": (0x50ABE0, 0x50B120, 0x870A4E, 0x2275610, 0x1EC5350),
        "t6zm_msstore": (0x50BD70, 0x50C2B0, 0x86E53E, 0x2273690, 0x1EC33D0)}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name)
             for build, rvas in RVAS.items() for rva, name in zip(rvas, NAMES)]


def main(exe):
    build = Path(exe).stem
    get, free, clear, tree, level = DATA[build]
    defines = ("T6_STORE", "T6_STORE_ZM") if build == "t6zm_msstore" else ("T6_STORE",)
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as image:
        lib = replay.build("client_fields_probe.cpp", tmp, ["bgame/bg_clientfields_store.cpp"], defines)
        for address, fn in [(get, lib.GetString), (free, lib.FreeString), (clear, lib.Clear)]:
            replay.hook(image, address, C.cast(fn, C.c_void_p).value)
        lib.CheckFields.argtypes = [C.c_void_p] * 8
        lookup, set_lookup, reverse, version, remove, shutdown = RVAS[build]
        args = (lookup, tree, set_lookup, reverse, level, version, remove, shutdown)
        result = lib.CheckFields(*(image.addr + rva for rva in args))
        assert result == 0, (build, result)


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
