"""Replay the UI frame timer, comma formatting and selected map name buffers."""
import ctypes as C
import sys
from pathlib import Path

import replay

NAMES = ("UI_UpdateTime", "UI_FormatStringWithCommas", "UI_SetMap")
RVAS = {
    "t6mp_msstore": (0x3FD000, 0x3FF670, 0x404DA0),
    "t6zm_msstore": (0x3FD9D0, 0x400210, 0x405930),
    "t6sp_msstore": (0x396160, 0x398D90, 0),
}
# uiInfo_s, map name, game type and G_ExitAfterConnectPaths.
LAYOUT = {
    "t6mp_msstore": (0x21214C0, 0x21213C0, 0x2121450, 0x297EB0),
    "t6zm_msstore": (0x211F540, 0x211F440, 0x211F4D0, 0x2963C0),
    "t6sp_msstore": (0x1C948E0, 0, 0, 0),
}
HASHES = {**replay.STORE_SHA256, "t6sp_msstore": "0404f79cb36394b14cfc3321b7aa126a08518531564fa042fc14b82debe45c89"}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name) for build, row in RVAS.items()
             for name, rva in zip(NAMES, row, strict=True) if rva]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE", "_atoi64=atoll", "_vsnprintf=vsnprintf"]
    if build != "t6mp_msstore":
        defines.append("T6_STORE_" + build[2:4].upper())
    with replay.tempdir() as tmp, replay.map_image(exe, HASHES[build]) as mem:
        lib = replay.build("ui_status_probe.cpp", tmp, ["ui/ui_status_store.cpp", "universal/q_shared.cpp"], defines)
        lib.CheckStatus.argtypes = [C.c_void_p] * 4 + [C.c_uint, C.c_uint]
        *layout, check = LAYOUT[build]
        if check:
            replay.hook(mem, check, C.cast(lib.ExitAfterConnectPaths, C.c_void_p).value)
        for op, rva in enumerate(RVAS[build]):
            if rva:
                for seed in range(8192):
                    diff = lib.CheckStatus(mem.addr + rva, *(mem.addr + x for x in layout), op, seed)
                    assert not diff, (NAMES[op], seed, diff)
                print(NAMES[op], "8192 inputs identical", flush=True)


if __name__ == "__main__":
    main(sys.argv[1])
