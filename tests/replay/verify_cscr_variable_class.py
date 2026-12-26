"""Script field registration, lookup and class cleanup against Store MP and ZM."""
import ctypes as C
import pathlib
import sys

import replay

NAMES = ["Scr_RemoveClassMap", "Scr_AddClassField", "Scr_GetOffset"]
# Functions, canonical table, count, gScrVarGlob, gScrVarPub, gScrClassMap, four hooks.
RVAS = {
    "t6mp_msstore": (0x510120, 0x5101C0, 0x510300, 0x2409300, 0x2269D0C, 0x2483A00, 0x2483E00, 0x90C9B0,
                     0x39AEB0, 0x50D080, 0x50C380, 0x50C6A0),
    "t6zm_msstore": (0x5112B0, 0x511350, 0x511490, 0x2407380, 0x2267D8C, 0x2481A80, 0x2481E80, 0x90A9B0,
                     0x39B150, 0x50E210, 0x50D510, 0x50D830),
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name)
             for build, rvas in RVAS.items() for name, rva in zip(NAMES, rvas)]


def main(exe):
    build = pathlib.Path(exe).stem
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("cscr_variable_class_probe.cpp", tmp, ["clientscript/cscr_variable_class_store.cpp"])
        rvas = (C.c_uint * 12)(*RVAS[build])
        for addr, hook in zip(rvas[8:], (lib.ErrorHook, lib.FreeHook, lib.FindHook, lib.NewHook)):
            replay.hook(mem, addr, C.cast(hook, C.c_void_p).value)
        lib.ClassRun.argtypes = [C.c_void_p, C.c_void_p] + [C.c_uint] * 5 + [C.c_void_p]
        lib.ClassRun.restype = None

        def check(op, inst, flags, count=3, offset=0):
            a, b = (C.c_uint * 15)(), (C.c_uint * 15)()
            args = op, inst, flags, count, offset
            lib.ClassRun(replay.base_of(mem), rvas, *args, a)
            lib.ClassRun(None, rvas, *args, b)
            assert list(a) == list(b), (NAMES[op], args, list(a), list(b))
            return a

        for inst in range(2):
            for flags in range(8):  # initialized, field array, entity array
                check(0, inst, flags)
            for count in (1, 3, 0x34BB, 0x34BC):
                for exists in (0, 16):
                    for offset in (0, 65535, 0x12345678):
                        a = check(1, inst, 7 | exists, count, offset)
                        if not a[-1]:
                            assert a[4] == offset & 0xffff
                    for found in (0, 8):
                        a = check(2, inst, 7 | exists | found, count)
                        assert a[-1] == int(count == 0x34BC and not exists)
                        if not a[-1] and not exists:
                            assert tuple(a[:2]) == (count + 1, 1)
        print(f"{build} class removal, registration, lookup and table limits identical")


if __name__ == "__main__":
    main(sys.argv[1])
