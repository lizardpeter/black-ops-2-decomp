"""Integer tokens, parser pushback and restored line numbers for menu scripts."""
import ctypes as C
import sys
from pathlib import Path

import replay

RVAS = {
    "t6mp_msstore": (0x43A6D0, 0x8A7DC0, 0x470E90, 0x4713B0),
    "t6zm_msstore": (0x43BA80, 0x8A5DC0, 0x471B80, 0x4720A0),
    "t6sp_msstore": (0x3CDCD0, 0x738D10, 0x4002C0, 0x4007E0),
}
HASHES = {**replay.STORE_SHA256, "t6sp_msstore": "0404f79cb36394b14cfc3321b7aa126a08518531564fa042fc14b82debe45c89"}
FUNCTIONS = [(build, f"{0x140000000 + row[0]:X}", "Int_Parse") for build, row in RVAS.items()]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE"]
    if build != "t6mp_msstore":
        defines.append("T6_STORE_" + build[2:4].upper())
    with replay.tempdir() as tmp, replay.map_image(exe, HASHES[build]) as mem:
        lib = replay.build("ui_int_parse_probe.cpp", tmp, ["ui/ui_utils_store.cpp"], defines)
        lib.CheckInteger.argtypes = [C.c_void_p, C.c_uint]
        rva, atoi, thread, parse = RVAS[build]
        replay.set_pointer(mem, atoi, C.cast(lib.ToInt, C.c_void_p).value)
        replay.hook(mem, thread, C.cast(lib.Thread, C.c_void_p).value)
        replay.hook(mem, parse, C.cast(lib.Parse, C.c_void_p).value)
        for seed in range(1024):
            diff = lib.CheckInteger(mem.addr + rva, seed)
            assert not diff, (seed, diff)
        print("Int_Parse 1024 inputs identical", flush=True)


if __name__ == "__main__":
    main(sys.argv[1])
