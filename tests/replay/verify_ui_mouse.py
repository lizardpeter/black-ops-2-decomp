"""Exercise list box hit testing through real screen placement and thumb calculations."""
import ctypes as C
from pathlib import Path
import sys

import replay

NAMES = ("Rect_ContainsPoint", "Item_ListBox_OverLB", "Item_ListBox_GetIndexForMouse",
         "Item_ListBox_ModalSelection", "Item_ListBox_MouseEnter")
RVAS = {
    "t6mp_msstore": (0x418210, 0x4217A0, 0x421A80, 0x421C50, 0x421E30),
    "t6zm_msstore": (0x419530, 0x422AC0, 0x422DA0, 0x422F70, 0x423150),
    "t6sp_msstore": (0x3A98E0, 0x3B3370, 0x3B3650, 0x3B3820, 0x3B3A10),
}
# scrPlaceView, s_hiResShot, cls.vidConfig.displayWidth.
LAYOUT = {
    "t6mp_msstore": (0xE63390, 0x27F1B60, 0x2CC0658),
    "t6zm_msstore": (0xE61410, 0x27EFBE0, 0x2CBE6D8),
    "t6sp_msstore": (0xBD7290, 0x23C8560, 0x27FEA58),
}
# UI_FeederCount, Item_ListBox_Viewmax and SetCursorPos, va, dvar find/register/set or set by name.
HOOKS = {
    "t6mp_msstore": (0x3F3400, 0x421300, 0x422310, 0x472000, 0x46B8B0, 0x46CA30, 0x46D3E0),
    "t6zm_msstore": (0x3F35A0, 0x422620, 0x423630, 0x472CF0, 0x46C5A0, 0x46D720, 0x46E0D0),
    "t6sp_msstore": (0x390250, 0x3B2ED0, 0x3B3EF0, 0x401430, 0, 0, 0, 0x3FC580),
}
HASHES = {**replay.STORE_SHA256, "t6sp_msstore": "0404f79cb36394b14cfc3321b7aa126a08518531564fa042fc14b82debe45c89"}
FUNCTIONS = [(b, f"{0x140000000 + rva:X}", n) for b, row in RVAS.items()
             for n, rva in zip(NAMES, row, strict=True)]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE"] + ([] if build == "t6mp_msstore" else ["T6_STORE_" + build[2:4].upper()])
    sources = ["ui/ui_mouse_store.cpp", "ui/ui_menu_controls_store.cpp", "client/screen_placement.cpp"]
    with replay.tempdir() as tmp, replay.map_image(exe, HASHES[build]) as mem:
        lib = replay.build("ui_mouse_probe.cpp", tmp, sources, defines)
        layout = (C.c_uint * 3)(*LAYOUT[build])
        lib.MouseHook.restype = C.c_void_p
        lib.CheckMouse.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint, C.c_uint, C.c_uint]
        for i, rva in enumerate(HOOKS[build]):
            if rva:
                replay.hook(mem, rva, lib.MouseHook(i))
        for op, rva in enumerate(RVAS[build]):
            for seed in range(8192):
                diff = lib.CheckMouse(mem.addr, layout, rva, op, seed)
                assert not diff, (NAMES[op], seed, diff)
            print(NAMES[op], "8192 inputs identical", flush=True)


if __name__ == "__main__":
    main(sys.argv[1])
