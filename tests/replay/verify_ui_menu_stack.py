"""Store MP menu stack, item transitions, event dispatch and focus restoration."""
import ctypes as C
import struct
import sys

import replay

FUNCTIONS = [("t6mp_msstore", va, name) for va, name in [
    ("1404199C0", "Menus_RemoveFromStack"), ("14042E120", "Menus_AnyFullScreenVisible"),
    ("140418FA0", "Item_UpdateAnimation"), ("140418070", "Menu_RunLeaveFocusScript"),
    ("140419CF0", "Menu_CallOnFocusDueToOpen"), ("140419E30", "Menus_Close"), ("14041A1D0", "Menus_CloseAll"),
]]


def main(exe):
    with replay.tempdir() as tmp, replay.map_image(exe) as mem:
        lib = replay.build("ui_menu_stack_probe.cpp", tmp, ["ui/ui_menu_stack_store.cpp"])
        lib.MenuHook.restype = C.c_void_p
        lib.RunMenu.argtypes = [C.c_void_p, C.c_uint, C.c_uint]
        replay.set_pointer(mem, 0x8A7BA0, lib.MenuHook(0))
        struct.pack_into("<I", mem.view, 0x449E974, 1)
        struct.pack_into("<I", mem.view, 0x21E448C, 0)
        replay.hook(mem, 0x418B70, lib.MenuHook(1))
        replay.hook(mem, 0x41E590, lib.MenuHook(2))
        for op, (_, _, name) in enumerate(FUNCTIONS):
            for seed in range(4096):
                assert not lib.RunMenu(replay.base_of(mem), op, seed), (name, seed)
            print(name, "4096 inputs identical", flush=True)


if __name__ == "__main__":
    main(sys.argv[1])
