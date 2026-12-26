"""Rectangle strips and highlighted borders: placement, ordered corners, colors and material."""
import ctypes as C
import sys
from pathlib import Path

import replay

NAMES = ("UI_DrawSides", "UI_DrawTopBottom", "UI_DrawRect", "UI_DrawHighlightRect")
RVAS = {
    "t6mp_msstore": (0x3FC0F0, 0x3FC230, 0x3FC350, 0x3FC430),
    "t6zm_msstore": (0x3FCAC0, 0x3FCC00, 0x3FCD20, 0x3FCE00),
    "t6sp_msstore": (0x395370, 0x3954B0, 0x3955D0, 0x3956B0),
}
HOOKS = {
    "t6mp_msstore": (0x21265A0, 0x19BBA0, 0x1F65E0, 0x71D0D0),
    "t6zm_msstore": (0x2124620, 0x19F210, 0x1F8230, 0x71AC80),
    "t6sp_msstore": (0x1CA5F50, 0x454C00, 0x1B28D0, 0x5C4AF0),
}
HASHES = {**replay.STORE_SHA256, "t6sp_msstore": "0404f79cb36394b14cfc3321b7aa126a08518531564fa042fc14b82debe45c89"}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name) for build, row in RVAS.items()
             for name, rva in zip(NAMES, row, strict=True)]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE"]
    if build != "t6mp_msstore":
        defines.append("T6_STORE_" + build[2:4].upper())
    with replay.tempdir() as tmp, replay.map_image(exe, HASHES[build]) as mem:
        lib = replay.build("ui_draw_rect_probe.cpp", tmp, ["ui/ui_draw_rect_store.cpp"], defines)
        lib.CheckBorder.argtypes = [C.c_void_p, C.c_void_p, C.c_uint, C.c_uint]
        white, *hooks = HOOKS[build]
        for addr, fn in zip(hooks, (lib.Stretch, lib.Place, lib.Quad), strict=True):
            replay.hook(mem, addr, C.cast(fn, C.c_void_p).value)
        for op, rva in enumerate(RVAS[build]):
            for seed in range(8192):
                diff = lib.CheckBorder(mem.addr + rva, mem.addr + white, op, seed)
                assert not diff, (NAMES[op], seed, diff)
            print(NAMES[op], "8192 inputs identical", flush=True)


if __name__ == "__main__":
    main(sys.argv[1])
