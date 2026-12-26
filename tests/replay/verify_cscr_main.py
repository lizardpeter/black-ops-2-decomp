"""Read and write generic script fields against Store MP and ZM, including absent assets, masked bits,
narrow integers, null strings, vector-to-yaw conversion and all unhandled field types."""
import ctypes as C
import pathlib
import sys

import replay

NAMES = ["Scr_GetGenericField", "Scr_SetGenericField"]
# Field entry points, gScrVmPub, VM getters, string assignment, parameter cleanup, VM adders and interning.
RVAS = {
    "t6mp_msstore": (0x504F70, 0x505280, 0x2483EF0, 0x51C9A0, 0x51CCE0, 0x51CDD0, 0x51D0D0, 0x50B540,
                     0x513100, 0x51D6E0, 0x51D900, 0x51D7E0, 0x51DA40, 0x50ABE0),
    "t6zm_msstore": (0x506100, 0x506410, 0x2481F70, 0x51DB30, 0x51DE70, 0x51DF60, 0x51E260, 0x50C6D0,
                     0x514290, 0x51E870, 0x51EA90, 0x51E970, 0x51EBD0, 0x50BD70),
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name)
             for build, rvas in RVAS.items() for name, rva in zip(NAMES, rvas)]


def main(exe):
    build = pathlib.Path(exe).stem
    get, set_field, pub, *hooks = RVAS[build]
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("cscr_main_probe.cpp", tmp, ["clientscript/cscr_main_store.cpp"])
        base = replay.base_of(mem)
        for address, name in zip(hooks, ("Int", "Float", "Const", "Vector", "Set", "Clear", "AddInt",
                                         "AddConst", "AddString", "AddVector", "Intern")):
            replay.hook(mem, address, C.cast(getattr(lib, name + "Hook"), C.c_void_p).value)
        lib.FieldRun.argtypes = [C.c_void_p, C.c_void_p] + [C.c_int] * 4 + [C.c_void_p]
        lib.FieldRun.restype = None
        for op, addr in enumerate((get, set_field)):
            for inst in range(2):
                for kind in range(-1, 22):
                    for mode in range(3):
                        args = op, inst, kind, mode
                        a, b = (C.c_uint * 38)(), (C.c_uint * 38)()
                        lib.FieldRun(base + addr, base + pub, *args, a)
                        lib.FieldRun(None, None, *args, b)
                        assert bytes(a) == bytes(b), (args, list(a), list(b))
                        if op and kind in (1, 2):
                            assert (a[3], a[5]) == (1, 0)  # B0469
            print(f"{NAMES[op]}: 138 identical field operations")


if __name__ == "__main__":
    main(sys.argv[1])
