"""Store thread sorting, usage, visit bits and persistent array pruning."""
import ctypes as C
import pathlib
import sys

import replay

NAMES = ["ThreadInfoCompare", "Scr_GetEndonUsage", "Scr_GetObjectUsage", "Scr_MakeValuePrimitive"]
# Functions, gScrVarGlob, gScrVarPub, FindVariable and RemoveVariableValue.
RVAS = {
    "t6mp_msstore": (0x50BAA0, 0x511910, 0x5119B0, 0x5120A0, 0x2483A00, 0x2483E00, 0x50C380, 0x50CAB0),
    "t6zm_msstore": (0x50CC30, 0x512AA0, 0x512B40, 0x513230, 0x2481A80, 0x2481E80, 0x50D510, 0x50DC40),
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name)
             for build, rvas in RVAS.items() for name, rva in zip(NAMES, rvas)]


def main(exe):
    build = pathlib.Path(exe).stem
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("cscr_variable_usage_probe.cpp", tmp, ["clientscript/cscr_variable_usage_store.cpp"])
        rvas = (C.c_uint * 8)(*RVAS[build])
        for address, name in zip(rvas[6:], ("Find", "Remove")):
            replay.hook(mem, address, C.cast(getattr(lib, name + "Hook"), C.c_void_p).value)
        lib.UsageRun.argtypes = [C.c_void_p] * 2 + [C.c_int] * 4 + [C.c_void_p]
        lib.UsageRun.restype = None

        def check(*args):
            a, b = (C.c_uint * 32)(), (C.c_uint * 32)()
            lib.UsageRun(replay.base_of(mem), rvas, *args, a)
            lib.UsageRun(None, rvas, *args, b)
            assert bytes(a) == bytes(b), (args, [(j, x, y) for j, (x, y) in enumerate(zip(a, b)) if x != y][:8])

        for inst in range(2):
            for mode in range(4):
                check(1, inst, 1, mode)
                for kind in range(14):
                    for op in (0, 2, 3):
                        check(op, inst, kind, mode)
        print(f"{build} thread ordering, endon and object usage, array pruning identical")


if __name__ == "__main__":
    main(sys.argv[1])
