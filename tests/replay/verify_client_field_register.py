"""Client field registration, version policy, duplicate replacement and allocation failures."""
import ctypes as C
from pathlib import Path

import replay

# Entry, BG_GetClientField, BG_GetClientFieldSetName, Hunk_AllocAlign, SL_GetStringOfSize, Com_Error.
TARGETS = {
    "t6mp_msstore": (0xB2BE0, 0xB2A50, 0xB22E0, 0x4656E0, 0x50ABE0, 0x39AEB0),
    "t6zm_msstore": (0xB3020, 0xB2E90, 0xB2720, 0x4663D0, 0x50BD70, 0x39B150),
}
FUNCTIONS = [(build, f"{0x140000000 + data[0]:X}", "BG_RegisterClientField") for build, data in TARGETS.items()]


def main(exe):
    build = Path(exe).stem
    entry, *hooks = TARGETS[build]
    defines = ("T6_STORE", "T6_STORE_ZM") if build == "t6zm_msstore" else ("T6_STORE",)
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as image:
        lib = replay.build("client_field_register_probe.cpp", tmp, ["bgame/bg_clientfields_register_store.cpp"], defines)
        for rva, hook in zip(hooks, (lib.Find, lib.Name, lib.Allocate, lib.Intern, lib.Failure)):
            replay.hook(image, rva, C.cast(hook, C.c_void_p).value)
        lib.CheckRegister.argtypes = [C.c_void_p]
        result = lib.CheckRegister(image.addr + entry)
        assert not result, (build, result)


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
