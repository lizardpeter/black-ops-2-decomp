"""Store MP dvar names, text conversion and setters. Replay the whole path up to Dvar_SetVariant."""
import ctypes as C
import itertools
import random
import sys

import replay

FUNCTIONS = [("t6mp_msstore", va, name) for va, name in (
    ("14046A3E0", "Dvar_IsValidName"),
    ("14046A890", "Dvar_StringToEnum"),
    ("14046ABD0", "Dvar_StringToValue"),
    ("14046D180", "Dvar_SetString"),
    ("14046D3E0", "Dvar_SetFromStringFromSource"),
    ("14046D040", "Dvar_SetVec2"),
    ("14046D230", "Dvar_SetColor"),
)]


def main(exe):
    with replay.tempdir() as tmp, replay.map_image(exe) as mem:
        lib = replay.build("dvar_conversion_probe.cpp", tmp, ["universal/dvar_conversion_store.cpp",
                                                            "universal/dvar_store.cpp"])
        lib.ConversionRun.argtypes = [C.c_void_p, C.c_int, C.c_int, C.c_int, C.c_char_p, C.c_int, C.c_int,
                                      C.c_float, C.c_float, C.c_float, C.c_void_p]
        lib.ConversionRun.restype = None
        a, b = (C.create_string_buffer(lib.ConversionSize()) for _ in range(2))
        for rva, fn in [(0x8A8230, lib.HookAlnum), (0x8A7DC0, lib.HookInt), (0x8A7E18, lib.HookInt64),
                        (0x8A7DD8, lib.HookFloat)]:
            replay.set_pointer(mem, rva, C.cast(fn, C.c_void_p).value)
        for rva, fn in [(0x46B300, lib.HookSet), (0x471EC0, lib.HookPrint), (0xB9A70, lib.HookScan)]:
            replay.hook(mem, rva, C.cast(fn, C.c_void_p).value)

        def check(op, kind=0, state=3, s=None, count=6, source=0, xyz=(0, 0, 0)):
            args = op, kind, state, s, count, source, *xyz
            lib.ConversionRun(int(FUNCTIONS[op][1], 16), *args, a)
            lib.ConversionRun(None, *args, b)
            assert a.raw == b.raw, (args, a.raw[:64], b.raw[:64])

        texts = [b"", b"low", b"High", b"hig", b"1", b"2", b"6", b"12", b"123Hz", b"0002", b"-1", b"2x",
                 b"4.5e-1", b" 2", b"0.1 0.5 1 2", b"( 1, -2.5, 3 )", b"(1, 2", b"1 2 x", b"4294967297",
                 b"9223372036854775807", b"-72345678901234567", b"nan", b"+inf"]
        for s in [None, *texts, *(b"cg_" + bytes([i]) + b"2" for i in range(128))]:
            check(0, s=s)
        for s, count in itertools.product(texts, range(7)):
            check(1, s=s, count=count)
        for kind, s in itertools.product(range(13), texts):
            check(2, kind, s=s)
        for state, s in itertools.product(range(4), [None, *texts, *(b"x" * i for i in (1023, 1024, 1200))]):
            check(3, 8, state, s)
            if s is not None:
                check(3, 7, state, s)
            for kind, source in itertools.product(range(13), range(4)):
                check(4, kind, state, s, source=source)
        rng = random.Random(0x46D230)
        values = [-1, -0.0, 0, 0.5, 1, 1.5, float("inf"), float("nan"), 1e-20, -1e30]
        values += [(i + 0.5) / 255 for i in range(256)]
        for x in values:
            xyz = (x, rng.choice(values), rng.choice(values))
            for state in range(4):
                for op, kind in [(5, 3), (5, 8), (6, 9), (6, 8)]:
                    check(op, kind, state, xyz=xyz)


if __name__ == "__main__":
    main(sys.argv[1])
