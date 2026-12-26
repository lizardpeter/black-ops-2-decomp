"""Replay client-field finalization, including the comparator and the registration checksum."""
import ctypes as C
from pathlib import Path

import replay

NAMES = ["BG_FinalizeClientFieldRegistration", "BG_SortClientFields", "BG_BuildHashFromClientFieldSystem"]
# Functions, scrMemTreePub, qsort import, Com_IsDedicatedServer, checksum service, Com_Error.
RVAS = {"t6mp_msstore": (0xB2720, 0xB1CE0, 0xB2390, 0x2275610, 0x8A8320, 0xA9960, 0x4E8740, 0x39AEB0),
        "t6zm_msstore": (0xB2B60, 0xB2120, 0xB27D0, 0x2273690, 0x8A6320, 0xA9960, 0x4E94E0, 0x39B150)}
FUNCTIONS = [(build, f"{0x140000000 + va:X}", name)
             for build, rvas in RVAS.items() for va, name in zip(rvas, NAMES)]


def main(exe):
    build = Path(exe).stem
    rvas = RVAS[build]
    defines = ("T6_STORE", "T6_STORE_ZM") if build == "t6zm_msstore" else ("T6_STORE",)
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as image:
        lib = replay.build("client_field_registration_probe.cpp", tmp, ["bgame/bg_clientfields_store.cpp"], defines)
        replay.set_pointer(image, rvas[4], C.cast(lib.Sort, C.c_void_p).value)
        for address, hook in zip(rvas[5:], (lib.Dedicated, lib.Continue, lib.Failure)):
            replay.hook(image, address, C.cast(hook, C.c_void_p).value)
        lib.CheckRegistration.argtypes = [C.c_void_p] * 4
        result = lib.CheckRegistration(*(image.addr + rva for rva in rvas[:4]))
        assert not result, (build, result)


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
