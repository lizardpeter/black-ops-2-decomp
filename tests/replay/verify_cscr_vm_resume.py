"""Store VM time bucket processing and rescheduling."""
import ctypes as C
import pathlib
import sys

import replay

NAMES = ["VM_Resume"]
# Function, gScrVarGlob/Pub, gScrVmPub/Glob, gFs, thread count, time end, pointer table,
# clock base flag and value, helper hooks and IAT slots.
RVAS = {
    "t6mp_msstore": (0x51BAC0, 0x2483A00, 0x2483E00, 0x2483EF0, 0x248C770, 0x24239A0, 0x4262188,
                     0x2275678, 0x2EFEE08, 0x449E974, 0x21E448C, 0x50C380, 0x50CAB0, 0x51A2F0, 0x514050,
                     0x50D080, 0x129B10, 0x50C830, 0x50CEE0, 0x50C6A0, 0x465D00, 0x8A7698, 0x8A76C0, 0x8A7BA0),
    "t6zm_msstore": (0x51CC50, 0x2481A80, 0x2481E80, 0x2481F70, 0x248A7F0, 0x2421A20, 0x4260208,
                     0x22736F8, 0x2EFCE88, 0x449CA04, 0x21E250C, 0x50D510, 0x50DC40, 0x51B480, 0x5151E0,
                     0x50E210, 0x12C440, 0x50D9C0, 0x50E070, 0x50D830, 0x4669F0, 0x8A5698, 0x8A56C0, 0x8A5BA0),
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name)
             for build, rvas in RVAS.items() for name, rva in zip(NAMES, rvas)]


def main(exe):
    build = pathlib.Path(exe).stem
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        sources = ["clientscript/cscr_vm_resume_store.cpp", "clientscript/cscr_variable_array_store.cpp"]
        lib = replay.build("cscr_vm_resume_probe.cpp", tmp, sources)
        rvas = (C.c_uint * 24)(*RVAS[build])
        hooks = ("Find", "Remove", "Restore", "Run", "Free", "Drop", "Get", "Alloc", "New", "Index")
        for address, name in zip(rvas[11:], hooks):
            replay.hook(mem, address, C.cast(getattr(lib, name + "Hook"), C.c_void_p).value)
        for address, hook in zip(rvas[21:], (lib.LockHook, lib.UnlockHook, lib.ClockHook)):
            replay.set_pointer(mem, address, C.cast(hook, C.c_void_p).value)
        lib.ResumeRun.argtypes = [C.c_void_p] * 2 + [C.c_int] * 4 + [C.c_void_p]
        lib.ResumeRun.restype = None

        def check(*args):
            a, b = (C.c_uint * 320)(), (C.c_uint * 320)()
            lib.ResumeRun(replay.base_of(mem), rvas, *args, a)
            lib.ResumeRun(None, rvas, *args, b)
            assert bytes(a) == bytes(b), (args, [(j, x, y) for j, (x, y) in enumerate(zip(a, b)) if x != y][:8])

        for inst in range(2):
            for flags in range(4):
                for count in (0, 1, 3):
                    for wait in (-1, 0, 19, 20, 21, 500):
                        check(inst, count, wait, flags)
        print(f"{build} time bucket processing, timeout boundaries and rescheduling identical")


if __name__ == "__main__":
    main(sys.argv[1])
