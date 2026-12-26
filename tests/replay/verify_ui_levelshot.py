"""Map levelshot caching, empty names, registration failures and invalid indices."""
import ctypes as C
import sys
from pathlib import Path

import replay

RVAS = {
    "t6mp_msstore": (0x409540, 0x2126570, 0x28382C8, 0x71A4E0),
    "t6zm_msstore": (0x40A7A0, 0x21245F0, 0x2836348, 0x718090),
}
NAME = "UI_GetMapLevelshot"
FUNCTIONS = [(build, f"{0x140000000 + row[0]:X}", NAME) for build, row in RVAS.items()]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE"] + (["T6_STORE_ZM"] if build == "t6zm_msstore" else [])
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("ui_levelshot_probe.cpp", tmp, ["ui/ui_main_store.cpp"], defines)
        lib.CheckLevelshot.argtypes = [C.c_void_p] * 3 + [C.c_uint]
        rva, info, default, register = RVAS[build]
        replay.hook(mem, register, C.cast(lib.Register, C.c_void_p).value)
        for seed in range(4096):
            diff = lib.CheckLevelshot(mem.addr + rva, mem.addr + info, mem.addr + default, seed)
            assert not diff, (NAME, seed, diff)
        print(NAME, "4096 inputs identical", flush=True)


if __name__ == "__main__":
    main(sys.argv[1])
