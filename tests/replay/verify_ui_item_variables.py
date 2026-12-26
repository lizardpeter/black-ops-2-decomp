"""Item dvar/profile parsing across item types and the two distinct border keyword handlers."""
import ctypes as C
import sys
from pathlib import Path

import replay

NAMES = ("ItemParse_dvar", "ItemParse_profile", "ItemParse_border", "MenuParse_border")
RVAS = {
    "t6mp_msstore": (0x437D10, 0x437E40, 0x436460, 0x433550),
    "t6zm_msstore": (0x4390C0, 0x4391F0, 0x437810, 0x434900),
    "t6sp_msstore": (0x3CB440, 0x3CB570, 0x3C9B90, 0x3C6C80),
}
HOOKS = {
    "t6mp_msstore": (0xB85E0, 0x43A560),
    "t6zm_msstore": (0xB8DA0, 0x43B910),
    "t6sp_msstore": (0xD61F0, 0x3CDB60),
}
HASHES = {**replay.STORE_SHA256, "t6sp_msstore": "0404f79cb36394b14cfc3321b7aa126a08518531564fa042fc14b82debe45c89"}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name) for build, row in RVAS.items()
             for name, rva in zip(NAMES, row, strict=True)]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE"]
    if build != "t6mp_msstore":
        defines.append("T6_STORE_" + build[2:4].upper())
    with replay.tempdir() as tmp, replay.map_image(exe, HASHES[build]) as mem:
        lib = replay.build("ui_item_variables_probe.cpp", tmp, ["ui/ui_shared_obj_store.cpp"], defines)
        lib.CheckItemVariable.argtypes = [C.c_void_p, C.c_uint, C.c_uint]
        for addr, fn in zip(HOOKS[build], (lib.ReadToken, lib.Intern), strict=True):
            replay.hook(mem, addr, C.cast(fn, C.c_void_p).value)
        for op, rva in enumerate(RVAS[build]):
            for seed in range(4096):
                diff = lib.CheckItemVariable(mem.addr + rva, op, seed)
                assert not diff, (NAMES[op], seed, diff)
            print(NAMES[op], "4096 inputs identical", flush=True)


if __name__ == "__main__":
    main(sys.argv[1])
