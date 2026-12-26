"""Menu priority, effect timing, script dispatch and sound command arguments."""
import ctypes as C
from pathlib import Path
import sys

import replay

NAMES = ("UI_PlaySound", "Script_Play", "Menus_SetupOpenMenu", "Menus_Open")
RVAS = {
    "t6mp_msstore": (0x4307F0, 0x41DC20, 0x425EF0, 0x425B30),
    "t6zm_msstore": (0x431B10, 0x41EF40, 0x427210, 0x426E50),
    "t6sp_msstore": (0, 0x3AED60, 0x3B7A70, 0x3B76B0),
}
# Clock, initialization flag, time base, keyCatchers, sound initialized, remove from stack, lose focus,
# gain focus, event, mouse, get command, push command, play, dedicated server and string parser.
HOOKS = {
    "t6mp_msstore": (0x8A7BA0, 0x449E974, 0x21E448C, 0xE61794, 0x24A3584, 0x4199C0, 0x419BD0,
                     0x419CF0, 0x41E770, 0x42E180, 0x56E140, 0x56E1B0, 0x56CB20, 0xA9960, 0x417170),
    "t6zm_msstore": (0x8A5BA0, 0x449CA04, 0x21E250C, 0xE5F814, 0x24A1604, 0x41ACE0, 0x41AEF0,
                     0x41B010, 0x41FA90, 0x42F4A0, 0x56F4A0, 0x56F510, 0x56DE80, 0xA9960, 0x418490),
    "t6sp_msstore": (0x738AE0, 0x4138A84, 0x1D55FD8, 0xBD2304, 0x2111C84, 0x3AADE0, 0x3AB010,
                     0x3AB130, 0x3B03C0, 0x3C1CB0, 0x4F8100, 0x4F8170, 0x4F6DA0, 0, 0x3A8660),
}
HASHES = {**replay.STORE_SHA256, "t6sp_msstore": "0404f79cb36394b14cfc3321b7aa126a08518531564fa042fc14b82debe45c89"}
FUNCTIONS = [(b, f"{0x140000000 + rva:X}", name) for b, row in RVAS.items()
             for name, rva in zip(NAMES, row, strict=True) if rva]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE"]
    if build != "t6mp_msstore":
        defines.append("T6_STORE_" + build[2:4].upper())
    with replay.tempdir() as tmp, replay.map_image(exe, HASHES[build]) as mem:
        lib = replay.build("ui_open_menu_probe.cpp", tmp, ["ui/ui_open_menu_store.cpp"], defines)
        lib.OpenHook.restype = C.c_void_p
        lib.CheckOpen.argtypes = [C.c_void_p, C.c_uint, C.c_uint, C.c_void_p, C.c_void_p, C.c_void_p]
        clock, initialized, base, catchers, init, remove, *hooks = HOOKS[build]
        replay.set_pointer(mem, clock, lib.OpenHook(0))
        mem[initialized:initialized + 4] = (1).to_bytes(4, "little")
        mem[base:base + 4] = bytes(4)
        for i, rva in enumerate(hooks, 1):
            if rva:
                replay.hook(mem, rva, lib.OpenHook(i))
        for op, rva in enumerate(RVAS[build]):
            if rva:
                for seed in range(4096):
                    assert not lib.CheckOpen(mem.addr + rva, op, seed, mem.addr + catchers, mem.addr + init,
                                             mem.addr + remove), (NAMES[op], seed)
                print(NAMES[op], "4096 inputs identical", flush=True)


if __name__ == "__main__":
    main(sys.argv[1])
