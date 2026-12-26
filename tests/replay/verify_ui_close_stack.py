"""Closing to a named menu, including duplicates, missing targets and nested stack clearing."""
import ctypes as C
import sys
from pathlib import Path

import replay

RVAS = {
    "t6mp_msstore": (0x404150, 0x21214C0, 0x419AC0, 0x419E30),
    "t6zm_msstore": (0x404C80, 0x211F540, 0x41ADE0, 0x41B150),
    "t6sp_msstore": (0x39D190, 0x1C948E0, 0x3AAEE0, 0x3AB270),
}
HASHES = {**replay.STORE_SHA256, "t6sp_msstore": "0404f79cb36394b14cfc3321b7aa126a08518531564fa042fc14b82debe45c89"}
NAME = "UI_CloseFromMenuToTopOfStack"
FUNCTIONS = [(build, f"{0x140000000 + row[0]:X}", NAME) for build, row in RVAS.items()]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE"]
    if build != "t6mp_msstore":
        defines.append("T6_STORE_" + build[2:4].upper())
    with replay.tempdir() as tmp, replay.map_image(exe, HASHES[build]) as mem:
        lib = replay.build("ui_close_stack_probe.cpp", tmp, ["ui/ui_main_store.cpp"], defines)
        lib.CheckCloseStack.argtypes = [C.c_void_p, C.c_void_p, C.c_uint]
        rva, context, find, close = RVAS[build]
        replay.hook(mem, find, C.cast(lib.Find, C.c_void_p).value)
        replay.hook(mem, close, C.cast(lib.Close, C.c_void_p).value)
        for seed in range(8192):
            diff = lib.CheckCloseStack(mem.addr + rva, mem.addr + context, seed)
            assert not diff, (NAME, seed, diff)
        print(NAME, "8192 inputs identical", flush=True)


if __name__ == "__main__":
    main(sys.argv[1])
