"""Exercise map count, index, load name and cursor selection with the same per-pack availability."""
import ctypes as C
from pathlib import Path
import sys

import replay

NAMES = ("UI_GetMapCount", "UI_GetMapIdForNum", "UI_GetMapLoadNameForCurrentIndex", "UI_OverrideCursorPos_Maps")
RVAS = {
    "t6mp_msstore": (0x3F6B10, 0x3F6D10, 0x3F74D0, 0x3F75B0),
    "t6zm_msstore": (0x3F6CB0, 0x3F6EB0, 0x3F7670, 0x3F7750),
}
# sharedUiInfo, ui_showDLCMaps, ui_preview, ui_mapPackChanged, game mode, availability query, Dvar_SetVariant, atoi, I_strncpyz.
LAYOUT = {
    "t6mp_msstore": (0x2126570, 0x2121330, 0x2121338, 0x2121328, 0x3ED8224, 0x3A6B90, 0x46B300, 0x8A7DC0, 0x471B00),
    "t6zm_msstore": (0x21245F0, 0x211F3B0, 0x211F3B8, 0x211F3A8, 0x3ED62A4, 0x3A6E90, 0x46BFF0, 0x8A5DC0, 0x4727F0),
}
FUNCTIONS = [(b, f"{0x140000000 + rva:X}", n) for b, row in RVAS.items()
             for n, rva in zip(NAMES, row, strict=True)]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE"] + (["T6_STORE_ZM"] if build == "t6zm_msstore" else [])
    sources = ["ui/ui_map_feeders_store.cpp", "universal/dvar.cpp", "universal/dvar_conversion_store.cpp"]
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("ui_map_feeders_probe.cpp", tmp, sources, defines)
        lib.MapHook.restype = C.c_void_p
        lib.CheckMap.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint, C.c_uint, C.c_uint]
        *globals_, available, set_variant, atoi, copy = LAYOUT[build]
        layout = (C.c_uint * 6)(*globals_, copy)
        replay.hook(mem, available, lib.MapHook(0))
        replay.hook(mem, set_variant, lib.MapHook(1))
        replay.set_pointer(mem, atoi, lib.MapHook(2))
        for op, rva in enumerate(RVAS[build]):
            for seed in range(4096):
                diff = lib.CheckMap(mem.addr, layout, rva, op, seed)
                assert not diff, (NAMES[op], seed, diff)
            print(NAMES[op], "4096 inputs identical", flush=True)


if __name__ == "__main__":
    main(sys.argv[1])
