"""Store clientscript VM entry, frame and stack restoration, thread wrappers and system initialization."""
import ctypes as C
import pathlib
import sys

import replay

NAMES = ["VM_Execute", "Scr_ExecEntThreadNum", "Scr_AddExecThread", "Scr_InitSystem"]
# Functions, gScrVarGlob/Pub, gScrVmPub/Glob, gFs, gThreadCount, error level, clock flag and
# base, helpers, timeGetTime IAT slot.
RVAS = {
    "t6mp_msstore": (0x51BE40, 0x51C200, 0x51C330, 0x51C430, 0x2483A00, 0x2483E00, 0x2483EF0,
                     0x248C770, 0x24239A0, 0x4262188, 0x24239E0, 0x449E974, 0x21E448C,
                     0x50CEE0, 0x5104B0, 0x513100, 0x129B10, 0x50CD30, 0x50D080, 0x5082A0, 0x514050, 0x8A7BA0),
    "t6zm_msstore": (0x51CFD0, 0x51D390, 0x51D4C0, 0x51D5C0, 0x2481A80, 0x2481E80, 0x2481F70,
                     0x248A7F0, 0x2421A20, 0x4260208, 0x2421A60, 0x449CA04, 0x21E250C,
                     0x50E070, 0x511640, 0x514290, 0x12C440, 0x50DEC0, 0x50E210, 0x509430, 0x5151E0, 0x8A5BA0),
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name)
             for build, rvas in RVAS.items() for name, rva in zip(NAMES, rvas)]


def main(exe):
    build = pathlib.Path(exe).stem
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("cscr_vm_execute_probe.cpp", tmp, ["clientscript/cscr_vm_execute_store.cpp"])
        rvas = (C.c_uint * 22)(*RVAS[build])
        for address, name in zip(rvas[13:], ("Alloc", "Entity", "Clear", "Drop", "Kill", "Free", "Error", "Run")):
            replay.hook(mem, address, C.cast(getattr(lib, name + "Hook"), C.c_void_p).value)
        replay.set_pointer(mem, rvas[-1], C.cast(lib.TimeHook, C.c_void_p).value)
        lib.ExecuteRun.argtypes = [C.c_void_p] * 2 + [C.c_int] * 5 + [C.c_void_p]
        lib.ExecuteRun.restype = None

        def check(*args):
            a, b = (C.c_uint * 1024)(), (C.c_uint * 1024)()
            lib.ExecuteRun(replay.base_of(mem), rvas, *args, a)
            lib.ExecuteRun(None, rvas, *args, b)
            assert bytes(a) == bytes(b), (args, [(j, x, y) for j, (x, y) in enumerate(zip(a, b)) if x != y][:8])

        for inst in range(2):
            check(3, inst, 0, 0, 0)
            for op in range(3):
                for depth in (0, 1, 29, 30, 31):
                    for nargs in (0, 2, 5):
                        for pending in (0, 1, 3):
                            check(op, inst, depth, nargs, pending)
        print(f"{build} VM execution frames, thread returns, errors and initialization identical")


if __name__ == "__main__":
    main(sys.argv[1])
