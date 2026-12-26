"""Check focus transfer and two-pass mouse traversal through menu and item callbacks."""
import ctypes as C
import sys
from pathlib import Path

import replay

NAMES = ("Item_SetFocus", "Item_MouseEnter", "Menu_HandleMouseMove", "Item_CorrectedTextRect")
RVAS = {
    "t6mp_msstore": (0x420F60, 0x422080, 0x42E180, 0x4262E0),
    "t6zm_msstore": (0x422280, 0x4233A0, 0x42F4A0, 0x427600),
    "t6sp_msstore": (0x3B2B40, 0x3B3C60, 0x3C1CB0, 0x3B7EC0),
}
# itemCapture, g_waitingForKey, uiInfo, item visibility, dvar enablement, hit test, event, script,
# cursor override, selection, list mouse enter, menu lookup and visibility.
LAYOUT = {
    "t6mp_msstore": (0x41157C8, 0x2155DE4, 0x21214C0, 0x439D80, 0x439E60, 0x418210, 0x41E770, 0x41E7F0,
                     0x3F4780, 0x3F4AB0, 0x421E30, 0x419AC0, 0x42E5D0),
    "t6zm_msstore": (0x4113848, 0x2153E64, 0x211F540, 0x43B130, 0x43B210, 0x419530, 0x41FA90, 0x41FB10,
                     0x3F4920, 0x3F4C50, 0x423150, 0x41ADE0, 0x42F8F0),
    "t6sp_msstore": (0x3EC75E0, 0x1CCDF20, 0x1C948E0, 0x3CD4B0, 0x3CD590, 0x3A98E0, 0x3B03C0, 0x3B0440,
                     0x391440, 0x391700, 0x3B3A10, 0x3AAEE0, 0x3C2100),
}
HASHES = {**replay.STORE_SHA256, "t6sp_msstore": "0404f79cb36394b14cfc3321b7aa126a08518531564fa042fc14b82debe45c89"}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name) for build, row in RVAS.items()
             for name, rva in zip(NAMES, row, strict=True) if rva != 0x4262E0]  # MP rect already recorded.


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE"]
    if build != "t6mp_msstore":
        defines.append("T6_STORE_" + build[2:4].upper())
    with replay.tempdir() as tmp, replay.map_image(exe, HASHES[build]) as mem:
        sources = ["ui/ui_focus_store.cpp", "ui/ui_menu_selection_store.cpp", "ui/ui_menu_controls_store.cpp",
                   "ui/ui_shared_store.cpp", "ui/ui_main_store.cpp"]
        lib = replay.build("ui_focus_probe.cpp", tmp, sources, defines,
                           fakes=["Item_IsVisible", "Item_RunEventScript", "Menus_FindByName"])
        lib.FocusHook.restype = C.c_void_p
        lib.CheckFocus.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint, C.c_uint, C.c_uint]
        layout = (C.c_uint * 3)(*LAYOUT[build][:3])
        for i, rva in enumerate(LAYOUT[build][3:]):
            replay.hook(mem, rva, lib.FocusHook(i))
        for op, rva in enumerate(RVAS[build]):
            for seed in range(8192):
                diff = lib.CheckFocus(mem.addr, layout, rva, op, seed)
                assert not diff, (NAMES[op], seed, diff)
            print(NAMES[op], "8192 inputs identical", flush=True)


if __name__ == "__main__":
    main(sys.argv[1])
