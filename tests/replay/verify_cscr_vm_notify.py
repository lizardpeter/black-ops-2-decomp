"""Store waittill event delivery, argument matching, stack growth and endon processing."""
import ctypes as C
import pathlib
import sys

import replay

NAMES = ["VM_Notify"]
# Function, gScrVarGlob/Pub, gScrVmPub/Glob, node pool, pointer table, scr_const, helper hooks and IAT slots.
RVAS = {
    "t6mp_msstore": (0x51AF60, 0x2483A00, 0x2483E00, 0x2483EF0, 0x248C770, 0x2275680, 0x2EFEE08, 0x1EF6A00,
                     0x50C380, 0x50CAB0, 0x519EF0, 0x50D080, 0x51AD00, 0x129A70, 0x50E260, 0x5082A0, 0x50C830,
                     0x50CEE0, 0x50C6A0, 0x465D00, 0x505A80, 0x505AF0, 0x505BC0, 0x8A7698, 0x8A76C0, 0x8A7A60),
    "t6zm_msstore": (0x51C0F0, 0x2481A80, 0x2481E80, 0x2481F70, 0x248A7F0, 0x2273700, 0x2EFCE88, 0x1EF4A80,
                     0x50D510, 0x50DC40, 0x51B080, 0x50E210, 0x51BE90, 0x12C3A0, 0x50F3F0, 0x509430, 0x50D9C0,
                     0x50E070, 0x50D830, 0x4669F0, 0x506C10, 0x506C80, 0x506D50, 0x8A5698, 0x8A56C0, 0x8A5A60),
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name)
             for build, rvas in RVAS.items() for name, rva in zip(NAMES, rvas)]


def main(exe):
    build = pathlib.Path(exe).stem
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        sources = ["clientscript/cscr_vm_notify_store.cpp", "clientscript/cscr_variable_array_store.cpp"]
        lib = replay.build("cscr_vm_notify_probe.cpp", tmp, sources)
        rvas = (C.c_uint * 26)(*RVAS[build])
        hooks = ("Find", "Remove", "Cancel", "Free", "Terminate", "Ref", "Equal", "Error",
                 "Get", "Alloc", "New", "Index", "Size", "Node", "Release")
        for address, name in zip(rvas[8:], hooks):
            replay.hook(mem, address, C.cast(getattr(lib, name + "Hook"), C.c_void_p).value)
        for address, hook in zip(rvas[23:], (lib.LockHook, lib.UnlockHook, lib.CopyHook)):
            replay.set_pointer(mem, address, C.cast(hook, C.c_void_p).value)
        lib.NotifyRun.argtypes = [C.c_void_p] * 2 + [C.c_int] * 5 + [C.c_void_p]
        lib.NotifyRun.restype = None

        def check(*args):
            a, b = (C.c_uint * 448)(), (C.c_uint * 448)()
            lib.NotifyRun(replay.base_of(mem), rvas, *args, a)
            lib.NotifyRun(None, rvas, *args, b)
            assert bytes(a) == bytes(b), (args, [(j, x, y) for j, (x, y) in enumerate(zip(a, b)) if x != y][:8])

        for inst in range(2):
            for flags in range(4):
                for mode in range(11):
                    for count in (0, 1, 2, 5):
                        check(inst, mode, count, flags, 22)
                for name in (41, 42):
                    check(inst, 4, 3, flags, name)
        print(f"{build} event delivery, waittill matching, stack growth and endon identical")


if __name__ == "__main__":
    main(sys.argv[1])
