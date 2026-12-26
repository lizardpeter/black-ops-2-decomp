"""Store packed stack unwinding, trimming, timed resumption and lazy array creation."""
import ctypes as C
import pathlib
import sys

import replay

NAMES = ["VM_TerminateStack", "VM_TrimStack", "GetArray"]
# Functions, gScrVarGlob/Pub, node pool, script pointer table, default function handles, helpers and IAT slots.
RVAS = {
    "t6mp_msstore": (0x51A540, 0x51A740, 0x50D750, 0x2483A00, 0x2483E00, 0x2275680, 0x2EFEE08, 0xA56880, 0xA568A0,
                     0x50C380, 0x50C830, 0x50CEE0, 0x50C6A0, 0x50CAB0, 0x129B10, 0x50CD30, 0x50D080, 0x50CBB0,
                     0x505BC0, 0x505C40, 0x465D00, 0x8A7698, 0x8A76C0),
    "t6zm_msstore": (0x51B6D0, 0x51B8D0, 0x50E8E0, 0x2481A80, 0x2481E80, 0x2273700, 0x2EFCE88, 0xA54880, 0xA548A0,
                     0x50D510, 0x50D9C0, 0x50E070, 0x50D830, 0x50DC40, 0x12C440, 0x50DEC0, 0x50E210, 0x50DD40,
                     0x506D50, 0x506DD0, 0x4669F0, 0x8A5698, 0x8A56C0),
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name)
             for build, rvas in RVAS.items() for name, rva in zip(NAMES, rvas)]


def main(exe):
    build = pathlib.Path(exe).stem
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        sources = ["clientscript/cscr_vm_trim_store.cpp", "clientscript/cscr_variable_array_store.cpp"]
        lib = replay.build("cscr_vm_trim_probe.cpp", tmp, sources)
        rvas = (C.c_uint * 23)(*RVAS[build])
        hooks = ("Find", "Get", "Alloc", "New", "Remove", "Drop", "Kill", "Free", "Clear", "Node", "Buffer", "Index")
        for address, name in zip(rvas[9:], hooks):
            replay.hook(mem, address, C.cast(getattr(lib, name + "Hook"), C.c_void_p).value)
        for address, hook in zip(rvas[21:], (lib.LockHook, lib.UnlockHook)):
            replay.set_pointer(mem, address, C.cast(hook, C.c_void_p).value)
        lib.TrimRun.argtypes = [C.c_void_p] * 2 + [C.c_int] * 5 + [C.c_void_p]
        lib.TrimRun.restype = None

        def check(*args):
            a, b = (C.c_uint * 256)(), (C.c_uint * 256)()
            lib.TrimRun(replay.base_of(mem), rvas, *args, a)
            lib.TrimRun(None, rvas, *args, b)
            assert bytes(a) == bytes(b), (args, [(j, x, y) for j, (x, y) in enumerate(zip(a, b)) if x != y][:8])

        for inst in range(2):
            for flags in range(4):
                check(2, inst, 0, 0, flags)
                for size in (0, 1, 4, 10):
                    for target in range(1, 2 + (size + 1) // 3):
                        check(0, inst, size, target, flags)
                        check(1, inst, size, target, flags)
        print(f"{build} packed stack termination, trimming, rescheduling and array creation identical")


if __name__ == "__main__":
    main(sys.argv[1])
