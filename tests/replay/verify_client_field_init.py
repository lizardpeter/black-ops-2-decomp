"""Client field initialization with and without pending callback storage."""
import ctypes as C
from pathlib import Path

import replay

# Entry, BG_GetFieldOffset, Hunk_AllocAlign, memset import, match, lerp and player netfield tables.
TARGETS = {
    "t6mp_msstore": (0xB1410, 0xB1380, 0x4656E0, 0x8A79E0, 0x900F10, 0x900EF8, 0xA686C0),
    "t6zm_msstore": (0xB1850, 0xB17C0, 0x4663D0, 0x8A59E0, 0x8FEF10, 0x8FEEF8, 0xA666F0),
}
FUNCTIONS = [(build, f"{0x140000000 + data[0]:X}", "BG_InitClientFields") for build, data in TARGETS.items()]


def main(exe):
    build = Path(exe).stem
    entry, lookup, allocate, fill, *tables = TARGETS[build]
    defines = ("T6_STORE", "T6_STORE_ZM") if build == "t6zm_msstore" else ("T6_STORE",)
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as image:
        lib = replay.build("client_field_init_probe.cpp", tmp, ["bgame/bg_clientfields_init_store.cpp"], defines)
        replay.hook(image, lookup, C.cast(lib.Lookup, C.c_void_p).value)
        replay.hook(image, allocate, C.cast(lib.Allocate, C.c_void_p).value)
        replay.set_pointer(image, fill, C.cast(lib.Fill, C.c_void_p).value)
        lib.CheckInit.argtypes = [C.c_void_p] * 4
        result = lib.CheckInit(image.addr + entry, *(image.addr + table for table in tables))
        assert not result, (build, result)


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
