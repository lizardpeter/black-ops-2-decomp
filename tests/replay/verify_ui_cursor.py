"""Check feeder-specific cursor overrides, the server range, and the network-map visibility pass."""
import ctypes as C
from pathlib import Path
import sys

import replay

NAMES = ("UI_MapCountByGameType", "UI_OverrideCursorPos")
RVAS = {"t6mp_msstore": (0x408FD0, 0x3F4780), "t6zm_msstore": (0x40A230, 0x3F4920)}
# sharedUiInfo, ui_currentNetMap, game type index dvar, playlist numGametypes, UI_FeederCount,
# Item_ListBox_Viewmax, UI_OverrideCursorPos_Maps, atoi.
LAYOUT = {
    "t6mp_msstore": (0x2126570, 0x2155DC0, 0x2155D98, 0x40AC608, 0x3F3400, 0x421300, 0x3F75B0, 0x8A7DC0),
    "t6zm_msstore": (0x21245F0, 0x2153E40, 0x2153E18, 0x40AA688, 0x3F35A0, 0x422620, 0x3F7750, 0x8A5DC0),
}
FUNCTIONS = [(b, f"{0x140000000 + rva:X}", n) for b, row in RVAS.items()
             for n, rva in zip(NAMES, row, strict=True)]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE"] + (["T6_STORE_ZM"] if build == "t6zm_msstore" else [])
    sources = ["ui/ui_feeders_store.cpp", "ui/ui_menu_controls_store.cpp", "universal/dvar.cpp"]
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("ui_cursor_probe.cpp", tmp, sources, defines)
        lib.CursorHook.restype = C.c_void_p
        lib.CheckCursor.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint, C.c_uint, C.c_uint]
        layout = (C.c_uint * 4)(*LAYOUT[build][:4])
        for i, rva in enumerate(LAYOUT[build][4:7]):
            replay.hook(mem, rva, lib.CursorHook(i))
        replay.set_pointer(mem, LAYOUT[build][7], lib.CursorHook(3))
        for op, rva in enumerate(RVAS[build]):
            for seed in range(8192):
                diff = lib.CheckCursor(mem.addr, layout, rva, op, seed)
                assert not diff, (NAMES[op], seed, diff)
            print(NAMES[op], "8192 inputs identical", flush=True)


if __name__ == "__main__":
    main(sys.argv[1])
