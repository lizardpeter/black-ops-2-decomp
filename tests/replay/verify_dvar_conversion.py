"""Store MP and Zombies dvar names, text conversion and setters. Replay the whole path up to Dvar_SetVariant."""
import ctypes as C
import itertools
import random
import sys
from pathlib import Path

import replay

NAMES = ["Dvar_IsValidName", "Dvar_StringToEnum", "Dvar_StringToValue", "Dvar_SetString",
         "Dvar_SetFromStringFromSource", "Dvar_SetVec2", "Dvar_SetColor"]
RVAS = {
    "t6mp_msstore": [0x46A3E0, 0x46A890, 0x46ABD0, 0x46D180, 0x46D3E0, 0x46D040, 0x46D230],
    "t6zm_msstore": [0x46B0D0, 0x46B580, 0x46B8C0, 0x46DE70, 0x46E0D0, 0x46DD30, 0x46DF20],
}
IMPORTS = {"t6mp_msstore": (0x8A8230, 0x8A7DC0, 0x8A7E18, 0x8A7DD8),
           "t6zm_msstore": (0x8A6230, 0x8A5DC0, 0x8A5E18, 0x8A5DD8)}
HOOKS = {"t6mp_msstore": (0x46B300, 0x471EC0, 0xB9A70), "t6zm_msstore": (0x46BFF0, 0x472BB0, 0xBA230)}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name) for build, rvas in RVAS.items()
             for rva, name in zip(rvas, NAMES, strict=True)]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE", "T6_STORE_ZM"] if build == "t6zm_msstore" else ["T6_STORE"]
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("dvar_conversion_probe.cpp", tmp, ["universal/dvar_conversion_store.cpp",
                                                            "universal/dvar_store.cpp"], defines)
        lib.ConversionRun.argtypes = [C.c_void_p, C.c_int, C.c_int, C.c_int, C.c_char_p, C.c_int, C.c_int,
                                      C.c_float, C.c_float, C.c_float, C.c_void_p]
        lib.ConversionRun.restype = None
        a, b = (C.create_string_buffer(lib.ConversionSize()) for _ in range(2))
        imports = (lib.HookAlnum, lib.HookInt, lib.HookInt64, lib.HookFloat)
        for rva, fn in zip(IMPORTS[build], imports, strict=True):
            replay.set_pointer(mem, rva, C.cast(fn, C.c_void_p).value)
        for rva, fn in zip(HOOKS[build], (lib.HookSet, lib.HookPrint, lib.HookScan), strict=True):
            replay.hook(mem, rva, C.cast(fn, C.c_void_p).value)

        def check(op, kind=0, state=3, s=None, count=6, source=0, xyz=(0, 0, 0)):
            args = op, kind, state, s, count, source, *xyz
            lib.ConversionRun(mem.addr + RVAS[build][op], *args, a)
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
