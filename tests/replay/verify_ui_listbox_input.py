"""Store list box input through real thumb, scroll, page, cursor-position and Home/End paths."""
import ctypes as C
from pathlib import Path
import sys

import replay

NAMES = ("Item_ListBox_Scroll", "Item_ListBox_HandleKey", "Scroll_ListBox_AutoFunc", "Scroll_ListBox_ThumbFunc")
RVAS = {
    "t6mp_msstore": (0x422550, 0x4226F0, 0x424AF0, 0x424B60),
    "t6zm_msstore": (0x423870, 0x423A10, 0x425E10, 0x425E80),
    "t6sp_msstore": (0x3B4180, 0x3B4230, 0x3B6550, 0x3B65C0),
}
# Rect_ContainsPoint, UI_FeederCount, UI_OverrideCursorPos, Item_ListBox_Viewmax, UI_OverrideKeyPress,
# UI_FeederSelection, Item_RunSingleEventScript, Item_RunEventScript, Dvar_SetIntFromSource, Menu_IsMenuOpenAndVisible.
HOOKS = {
    "t6mp_msstore": (0x418210, 0x3F3400, 0x3F4780, 0x421300, 0x3F44D0, 0x3F4AB0, 0x41E590, 0x41E770, 0x46CDF0, 0x3FFA90),
    "t6zm_msstore": (0x419530, 0x3F35A0, 0x3F4920, 0x422620, 0x3F4670, 0x3F4C50, 0x41F8B0, 0x41FA90, 0x46DAE0, 0x400630),
    "t6sp_msstore": (0x3A98E0, 0x390250, 0x391440, 0x3B2ED0, 0x391190, 0x391700, 0x3B01E0, 0x3B03C0, 0x3FBEE0),
}
CLICK = {"t6mp_msstore": 0x41157DC, "t6zm_msstore": 0x411385C, "t6sp_msstore": 0x3EC75F8}
HASHES = {**replay.STORE_SHA256, "t6sp_msstore": "0404f79cb36394b14cfc3321b7aa126a08518531564fa042fc14b82debe45c89"}
FUNCTIONS = [(b, f"{0x140000000 + rva:X}", n) for b, row in RVAS.items()
             for n, rva in zip(NAMES, row, strict=True)]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE"] + ([] if build == "t6mp_msstore" else ["T6_STORE_" + build[2:4].upper()])
    sources = ["ui/ui_listbox_input_store.cpp", "ui/ui_menu_controls_store.cpp", "ui/ui_shared_store.cpp"]
    fakes = ["Item_ListBox_Viewmax", "Item_RunSingleEventScript", "Item_RunEventScript"]
    with replay.tempdir() as tmp, replay.map_image(exe, HASHES[build]) as mem:
        lib = replay.build("ui_listbox_input_probe.cpp", tmp, sources, defines, fakes)
        lib.InputHook.restype = C.c_void_p
        lib.CheckInput.argtypes = [C.c_void_p, C.c_void_p, C.c_uint, C.c_uint]
        for i, rva in enumerate(HOOKS[build]):
            replay.hook(mem, rva, lib.InputHook(i))
        for op, rva in enumerate(RVAS[build]):
            total = 32768 if op == 1 else 8192
            for seed in range(total):
                diff = lib.CheckInput(mem.addr + rva, mem.addr + CLICK[build], op, seed)
                assert not diff, (NAMES[op], seed, diff)
            print(NAMES[op], total, "inputs identical", flush=True)


if __name__ == "__main__":
    main(sys.argv[1])
