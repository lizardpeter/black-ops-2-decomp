"""Store script pointer indexing and typed reference increments against MP and ZM. Preserve the real
tree insertion helper and compare assigned handles, topology, lock failures and reference counts."""
import ctypes as C
import pathlib
import sys

import replay

NAMES = ["Store_ScriptPointerIndex", "AddRefToValue"]
# Functions, mutex, ordered map, pointer vector, gScrVarGlob, scrMemTreePub, insertion,
# lock/error/unlock import slots, grow, tree size error and operator new.
RVAS = {
    "t6mp_msstore": (0x465D00, 0x129A70, 0x300D500, 0x2FFD570, 0x2EFEE08, 0x2483A00, 0x2275610, 0x1C33A0,
                     0x8A7698, 0x8A7688, 0x8A76C0, 0x465F10, 0x1BF9C0, 0x78A6B4),
    "t6zm_msstore": (0x4669F0, 0x12C3A0, 0x300B580, 0x2FFB5F0, 0x2EFCE88, 0x2481A80, 0x2273690, 0x1C4E00,
                     0x8A5698, 0x8A5688, 0x8A56C0, 0x466C00, 0x1C1420, 0x7881F4),
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name)
             for build, rvas in RVAS.items() for name, rva in zip(NAMES, rvas)]


def main(exe):
    build = pathlib.Path(exe).stem
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("cscr_variable_pointer_probe.cpp", tmp, ["clientscript/cscr_variable_pointer_store.cpp"])
        base = replay.base_of(mem)
        rvas = (C.c_uint * 14)(*RVAS[build])
        for addr, hook in zip(rvas[8:11], (lib.LockHook, lib.ErrorHook, lib.UnlockHook)):
            replay.set_pointer(mem, addr, C.cast(hook, C.c_void_p).value)
        for addr, hook in zip(rvas[11:], (lib.GrowHook, lib.TreeSizeHook, lib.AllocateHook)):
            replay.hook(mem, addr, C.cast(hook, C.c_void_p).value)
        lib.PointerRun.argtypes = [C.c_void_p] * 3 + [C.c_int] * 4 + [C.c_ushort, C.c_void_p]
        lib.PointerRun.restype = None

        def check(*args):
            a, b = (C.c_uint * 74)(), (C.c_uint * 74)()
            lib.PointerRun(base, rvas, base + rvas[7], *args, a)
            lib.PointerRun(None, rvas, base + rvas[7], *args, b)
            assert list(a) == list(b), (args, list(a), list(b))
            return a

        for mode in range(4):
            a = check(0, 0, 0, mode, 0)
            if mode < 2:
                assert tuple(a[:4]) == (16, 16, 0, 0)
                assert a[5] == a[6] == 13
            else:
                assert a[3] == (57 if mode == 2 else 123)
        for inst in range(2):
            for kind in (0, 1, 2, 3, 4, 7, 0xC):
                for refs in (0, 19, 65535):
                    for mode in (0, 1, 2):
                        check(1, inst, kind, mode, refs)
        print(f"{build} script pointer map, mutex and typed references identical")


if __name__ == "__main__":
    main(sys.argv[1])
