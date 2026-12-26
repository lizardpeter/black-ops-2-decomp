"""Store notification list cancellation and waittill/endon cleanup."""
import ctypes as C
import pathlib
import sys

import replay

NAMES = ["VM_CancelNotifyInternal", "VM_CancelNotify", "Scr_CancelWaittill", "Scr_CancelNotifyList"]
# Functions, gScrVarGlob/Pub, memory tree, pointer table, helper hooks, lock and unlock IAT slots.
RVAS = {
    "t6mp_msstore": (0x519EF0, 0x51A020, 0x51A9B0, 0x51B860, 0x2483A00, 0x2483E00, 0x2275610, 0x2EFEE08,
                     0x50C380, 0x50CAB0, 0x50D080, 0x50B120, 0x51A740, 0x8A7698, 0x8A76C0),
    "t6zm_msstore": (0x51B080, 0x51B1B0, 0x51BB40, 0x51C9F0, 0x2481A80, 0x2481E80, 0x2273690, 0x2EFCE88,
                     0x50D510, 0x50DC40, 0x50E210, 0x50C2B0, 0x51B8D0, 0x8A5698, 0x8A56C0),
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name)
             for build, rvas in RVAS.items() for name, rva in zip(NAMES, rvas)]


def main(exe):
    build = pathlib.Path(exe).stem
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("cscr_vm_cancel_probe.cpp", tmp, ["clientscript/cscr_vm_cancel_store.cpp"])
        rvas = (C.c_uint * 15)(*RVAS[build])
        for address, name in zip(rvas[8:], ("Find", "Remove", "Free", "String", "Trim")):
            replay.hook(mem, address, C.cast(getattr(lib, name + "Hook"), C.c_void_p).value)
        for address, hook in zip(rvas[13:], (lib.LockHook, lib.UnlockHook)):
            replay.set_pointer(mem, address, C.cast(hook, C.c_void_p).value)
        lib.CancelRun.argtypes = [C.c_void_p] * 2 + [C.c_int] * 4 + [C.c_void_p]
        lib.CancelRun.restype = None

        def check(*args):
            a, b = (C.c_uint * 256)(), (C.c_uint * 256)()
            lib.CancelRun(replay.base_of(mem), rvas, *args, a)
            lib.CancelRun(None, rvas, *args, b)
            assert bytes(a) == bytes(b), (args, [(j, x, y) for j, (x, y) in enumerate(zip(a, b)) if x != y][:8])

        for inst in range(2):
            for flags in range(8):
                for op in range(3):
                    check(op, inst, 3, flags)
                for mode in range(6):
                    check(3, inst, mode, flags)
        print(f"{build} notification list, waittill and endon cancellation identical")


if __name__ == "__main__":
    main(sys.argv[1])
