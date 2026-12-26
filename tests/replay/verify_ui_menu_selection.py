"""Menu selection by name, focus, control inheritance and list box feeder."""
import ctypes as C
import sys
from pathlib import Path

import replay

NAMES = ("Menu_SetFeederSelection", "Menu_PaintClientNum", "Menu_GetFocused")
RVAS = {
    "t6mp_msstore": (0x42DF40, 0x42F8D0, 0),
    "t6zm_msstore": (0x42F260, 0x430BF0, 0),
    "t6sp_msstore": (0x3C1AE0, 0x3C33F0, 0x3C1A80),
}
# Menus_FindByName, Item_ListBox_Viewmax, UI_FeederCount, Item_ListBox_SetCursorPos.
HOOKS = {
    "t6mp_msstore": (0x419AC0, 0x421300, 0x3F3400, 0x422310),
    "t6zm_msstore": (0x41ADE0, 0x422620, 0x3F35A0, 0x423630),
    "t6sp_msstore": (0x3AAEE0, 0x3B2ED0, 0x390250, 0x3B3EF0),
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
        lib = replay.build("ui_menu_selection_probe.cpp", tmp, ["ui/ui_menu_selection_store.cpp"], defines)
        lib.SelectionHook.restype = C.c_void_p
        lib.CheckSelection.argtypes = [C.c_void_p, C.c_uint, C.c_uint]
        for i, hook in enumerate(HOOKS[build]):
            replay.hook(mem, hook, lib.SelectionHook(i))
        for op, rva in enumerate(RVAS[build]):
            if rva:
                for seed in range(8192):
                    assert not lib.CheckSelection(mem.addr + rva, op, seed), (NAMES[op], seed)
                print(NAMES[op], "8192 inputs identical", flush=True)


if __name__ == "__main__":
    main(sys.argv[1])
