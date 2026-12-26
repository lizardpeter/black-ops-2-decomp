"""Server browser count reset, sort comparisons and binary insertion side effects."""
import ctypes as C
import sys
from pathlib import Path

import replay

NAMES = ("UI_ClearDisplayedServers", "UI_BinaryServerInsertion", "UI_ServersQsortCompare")
RVAS = {
    "t6mp_msstore": (0x415970, 0x415A20, 0x416470),
    "t6zm_msstore": (0x416CD0, 0x416D80, 0x4177D0),
    "t6sp_msstore": (0x3A6ED0, 0x3A6F80, 0x3A7AD0),
}
# Server status, cls, ui_netSource, atoi and LAN_CompareServers.
LAYOUT = {
    "t6mp_msstore": (0x213C908, 0x2CB7C80, 0x2155CF8, 0x8A7DC0, 0x1BF010),
    "t6zm_msstore": (0x213A988, 0x2CB5D00, 0x2153D78, 0x8A5DC0, 0x1C0A70),
    "t6sp_msstore": (0x1CB3C28, 0x27F6480, 0x1CCDEC0, 0x738D10, 0x45E6D0),
}
HASHES = {**replay.STORE_SHA256, "t6sp_msstore": "0404f79cb36394b14cfc3321b7aa126a08518531564fa042fc14b82debe45c89"}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name) for build, row in RVAS.items()
             for name, rva in zip(NAMES, row, strict=True)]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE", "_atoi64=atoll", "_vsnprintf=vsnprintf"]
    if build != "t6mp_msstore":
        defines.append("T6_STORE_" + build[2:4].upper())
    sources = ["ui/ui_server_list_store.cpp", "universal/dvar.cpp"]
    with replay.tempdir() as tmp, replay.map_image(exe, HASHES[build]) as mem:
        lib = replay.build("ui_server_list_probe.cpp", tmp, sources, defines)
        lib.CheckServer.argtypes = [C.c_void_p] * 4 + [C.c_uint, C.c_uint]
        *data, atoi, compare = LAYOUT[build]
        replay.set_pointer(mem, atoi, C.cast(lib.ToInt, C.c_void_p).value)
        replay.hook(mem, compare, C.cast(lib.Compare, C.c_void_p).value)
        for op, rva in enumerate(RVAS[build]):
            for seed in range(4096):
                diff = lib.CheckServer(mem.addr + rva, *(mem.addr + x for x in data), op, seed)
                assert not diff, (NAMES[op], seed, diff)
            print(NAMES[op], "4096 inputs identical", flush=True)


if __name__ == "__main__":
    main(sys.argv[1])
