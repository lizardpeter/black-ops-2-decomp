"""Store MP and Zombies menu stacks, item transitions, event dispatch and focus restoration."""
import ctypes as C
import struct
import sys
from pathlib import Path

import replay

NAMES = ["Menus_RemoveFromStack", "Menus_AnyFullScreenVisible", "Item_UpdateAnimation", "Menu_RunLeaveFocusScript",
         "Menu_CallOnFocusDueToOpen", "Menus_Close", "Menus_CloseAll"]
RVAS = {
    "t6mp_msstore": [0x4199C0, 0x42E120, 0x418FA0, 0x418070, 0x419CF0, 0x419E30, 0x41A1D0],
    "t6zm_msstore": [0x41ACE0, 0x42F440, 0x41A2C0, 0x419390, 0x41B010, 0x41B150, 0x41B4F0],
}
# Clock import, initialized, sys_timeBase, Item_LerpAnimationParameters, Item_RunSingleEventScript, Item_RunEventScript.
HOOKS = {
    "t6mp_msstore": (0x8A7BA0, 0x449E974, 0x21E448C, 0x418B70, 0x41E590, 0x41E770),
    "t6zm_msstore": (0x8A5BA0, 0x449CA04, 0x21E250C, 0x419E90, 0x41F8B0, 0x41FA90),
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name) for build, rvas in RVAS.items()
             for rva, name in zip(rvas, NAMES, strict=True)]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE", "T6_STORE_ZM"] if build == "t6zm_msstore" else ["T6_STORE"]
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("ui_menu_stack_probe.cpp", tmp, ["ui/ui_menu_stack_store.cpp"], defines)
        lib.MenuHook.restype = C.c_void_p
        lib.RunMenu.argtypes = [C.c_void_p, C.c_uint, C.c_uint, C.c_uint, C.c_uint]
        clock, initialized, time_base, lerp, script, event = HOOKS[build]
        replay.set_pointer(mem, clock, lib.MenuHook(0))
        struct.pack_into("<I", mem.view, initialized, 1)
        struct.pack_into("<I", mem.view, time_base, 0)
        replay.hook(mem, lerp, lib.MenuHook(1))
        replay.hook(mem, script, lib.MenuHook(2))
        for op, rva in enumerate(RVAS[build]):
            for seed in range(4096):
                assert not lib.RunMenu(mem.addr, event, rva, op, seed), (NAMES[op], seed)
            print(NAMES[op], "4096 inputs identical", flush=True)


if __name__ == "__main__":
    main(sys.argv[1])
