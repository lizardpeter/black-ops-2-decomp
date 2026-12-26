"""Check menu script token consumption, menu dvar lookup and arithmetic."""
import ctypes as C
import sys
from pathlib import Path

import replay

NAMES = ("Script_Open", "Script_OpenImmediate", "Script_OpParse")
RVAS = {
    "t6mp_msstore": (0x41A760, 0x41AA40, 0x41B080),
    "t6zm_msstore": (0x41BA80, 0x41BD60, 0x41C3A0),
    "t6sp_msstore": (0x3ABC30, 0x3ABF10, 0x3AC1F0),
}
HOOKS = {
    "t6mp_msstore": (0x8A7DC0, 0x417170, 0x46B8B0, 0x425D90, 0x425E40),
    "t6zm_msstore": (0x8A5DC0, 0x418490, 0x46C5A0, 0x4270B0, 0x427160),
    "t6sp_msstore": (0x738D10, 0x3A8660, 0x3FB010, 0x3B7910, 0x3B79C0),
}
HASHES = {**replay.STORE_SHA256, "t6sp_msstore": "0404f79cb36394b14cfc3321b7aa126a08518531564fa042fc14b82debe45c89"}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name) for build, row in RVAS.items()
             for name, rva in zip(NAMES, row, strict=True)]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE", "_atoi64=atoll", "_vsnprintf=vsnprintf"]
    if build != "t6mp_msstore":
        defines.append("T6_STORE_" + build[2:4].upper())
    with replay.tempdir() as tmp, replay.map_image(exe, HASHES[build]) as mem:
        lib = replay.build("ui_script_parse_probe.cpp", tmp, ["ui/ui_shared_store.cpp", "universal/q_shared.cpp"],
                           defines, fakes=["String_Parse", "Menus_OpenByName", "Menus_OpenImmediateByName"])
        lib.CheckParse.argtypes = [C.c_void_p, C.c_uint, C.c_uint]
        atoi, *hooks = HOOKS[build]
        replay.set_pointer(mem, atoi, C.cast(lib.ToInt, C.c_void_p).value)
        for rva, target in zip(hooks, (lib.Parse, lib.Find, lib.Open, lib.Immediate), strict=True):
            replay.hook(mem, rva, C.cast(target, C.c_void_p).value)
        for op, rva in enumerate(RVAS[build]):
            for seed in range(8192):
                assert not lib.CheckParse(mem.addr + rva, op, seed), (NAMES[op], seed)
            print(NAMES[op], "8192 inputs identical", flush=True)


if __name__ == "__main__":
    main(sys.argv[1])
