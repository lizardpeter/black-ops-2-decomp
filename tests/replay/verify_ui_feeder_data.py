"""Check return status and both expression outputs through the normal and extended list queries."""
import ctypes as C
from pathlib import Path
import sys

import replay

NAMES = ("UI_FeederData", "UI_FeederDataExtended", "UI_Project_FeederDataExtended")
RVAS = {
    "t6mp_msstore": (0x3F5570, 0x3F4D70, 0x3F7800),
    "t6zm_msstore": (0x3F5710, 0x3F4F10, 0x3F79A0),
    "t6sp_msstore": (0x392070, 0, 0),
}
# clientGameStates, UI_FeederCount, atoi, I_stricmp.
LAYOUT = {
    "t6mp_msstore": (0x1EF91E0, 0x3F3400, 0x8A7DC0, 0x471C80),
    "t6zm_msstore": (0x1EF7260, 0x3F35A0, 0x8A5DC0, 0x472970),
    "t6sp_msstore": (0x1C14EE8, 0x390250, 0x738D10, 0x4010B0),
}
HASHES = {**replay.STORE_SHA256, "t6sp_msstore": "0404f79cb36394b14cfc3321b7aa126a08518531564fa042fc14b82debe45c89"}
FUNCTIONS = [(b, f"{0x140000000 + rva:X}", n) for b, row in RVAS.items()
             for n, rva in zip(NAMES, row, strict=True) if rva]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE"] + ([] if build == "t6mp_msstore" else ["T6_STORE_" + build[2:4].upper()])
    sources = ["ui/ui_feeder_data_store.cpp", "qcommon/com_clients.cpp"]
    with replay.tempdir() as tmp, replay.map_image(exe, HASHES[build]) as mem:
        lib = replay.build("ui_feeder_data_probe.cpp", tmp, sources, defines)
        lib.DataHook.restype = C.c_void_p
        lib.CheckData.argtypes = [C.c_void_p, C.c_void_p, C.c_void_p, C.c_uint, C.c_uint]
        states, count, atoi, compare = LAYOUT[build]
        replay.hook(mem, count, lib.DataHook(0))
        replay.set_pointer(mem, atoi, lib.DataHook(1))
        for op, rva in enumerate(RVAS[build]):
            if not rva:
                continue
            for seed in range(8192):
                diff = lib.CheckData(mem.addr + rva, mem.addr + states, mem.addr + compare, op, seed)
                assert not diff, (NAMES[op], seed, diff)
            print(NAMES[op], "8192 inputs identical", flush=True)


if __name__ == "__main__":
    main(sys.argv[1])
