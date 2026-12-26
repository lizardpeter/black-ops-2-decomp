"""Store menu focus and list box controls. Compare callbacks, state and exact float results."""
import ctypes as C
import sys
from pathlib import Path

import replay

NAMES = ("Menu_ClearFocus", "Menu_LoseFocusDueToOpen", "Item_ListBox_MaxScroll", "Item_ListBox_ThumbPosition",
         "Item_ListBox_Page")
RVAS = {
    "t6mp_msstore": (0x4180F0, 0x419BD0, 0x421280, 0x4214C0, 0x4224B0),
    "t6zm_msstore": (0x419410, 0x41AEF0, 0x4225A0, 0x4227E0, 0x4237D0),
    "t6sp_msstore": (0x3A97C0, 0x3AB010, 0, 0x3B3090, 0x3B40E0),
}
# Item_RunEventScript, Menu_RunLeaveFocusScript, UI_FeederCount, Item_ListBox_Viewmax, Item_ListBox_SetCursorPos.
HOOKS = {
    "t6mp_msstore": (0x41E770, 0x418070, 0x3F3400, 0x421300, 0x422310),
    "t6zm_msstore": (0x41FA90, 0x419390, 0x3F35A0, 0x422620, 0x423630),
    "t6sp_msstore": (0x3B03C0, 0x3A9740, 0x390250, 0x3B2ED0, 0x3B3EF0),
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
        lib = replay.build("ui_controls_probe.cpp", tmp, ["ui/ui_menu_controls_store.cpp"], defines)
        lib.ControlHook.restype = C.c_void_p
        lib.CheckControl.argtypes = [C.c_void_p, C.c_uint, C.c_uint]
        for i, hook in enumerate(HOOKS[build]):
            replay.hook(mem, hook, lib.ControlHook(i))
        for op, rva in enumerate(RVAS[build]):
            if rva:
                for seed in range(4096):
                    assert not lib.CheckControl(mem.addr + rva, op, seed), (NAMES[op], seed)
                print(NAMES[op], "4096 inputs identical", flush=True)


if __name__ == "__main__":
    main(sys.argv[1])
