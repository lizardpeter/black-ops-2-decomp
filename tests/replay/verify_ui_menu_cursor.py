"""Menu cursor traversal, including rejection, wraps and text entry field selection."""
import ctypes as C
import sys
from pathlib import Path

import replay

NAMES = ("Menu_SetPrevCursorItem", "Menu_SetNextCursorItem")
RVAS = {
    "t6mp_msstore": (0x4255E0, 0x425700),
    "t6zm_msstore": (0x426900, 0x426A20),
    "t6sp_msstore": (0x3B7170, 0x3B7290),
}
# Item_SetFocus, Dvar_SetIntFromSource, ui_ignoreMousePos and ui_prevTextEntryBox.
HOOKS = {
    "t6mp_msstore": (0x420F60, 0x46CDF0, 0x21214A8, 0x2121350),
    "t6zm_msstore": (0x422280, 0x46DAE0, 0x211F528, 0x211F3D0),
    "t6sp_msstore": (0x3B2B40, 0x3FBEE0, 0x1C948D0, 0x1C94758),
}
HASHES = {**replay.STORE_SHA256, "t6sp_msstore": "0404f79cb36394b14cfc3321b7aa126a08518531564fa042fc14b82debe45c89"}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name) for build, row in RVAS.items()
             for name, rva in zip(NAMES, row, strict=True) if rva]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE"]
    if build != "t6mp_msstore":
        defines.append("T6_STORE_" + build[2:4].upper())
    with replay.tempdir() as tmp, replay.map_image(exe, HASHES[build]) as mem:
        lib = replay.build("ui_menu_cursor_probe.cpp", tmp, ["ui/ui_menu_cursor_store.cpp", "universal/dvar.cpp"], defines)
        lib.CursorHook.restype = C.c_void_p
        lib.CheckCursor.argtypes = [C.c_void_p, C.c_uint, C.c_uint]
        for i, hook in enumerate(HOOKS[build]):
            if i < 2:
                replay.hook(mem, hook, lib.CursorHook(i))
            else:
                replay.set_pointer(mem, hook, lib.CursorHook(i))
        for op, rva in enumerate(RVAS[build]):
            for seed in range(8192):
                assert not lib.CheckCursor(mem.addr + rva, op, seed), (NAMES[op], seed)
            print(NAMES[op], "8192 inputs identical", flush=True)


if __name__ == "__main__":
    main(sys.argv[1])
