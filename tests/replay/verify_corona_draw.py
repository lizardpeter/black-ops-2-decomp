"""Compare corona slot selection, visibility ramps, lifetime and render calls."""
import ctypes as C
from pathlib import Path
import sys

import replay

NAMES = ["RB_DrawCorona", "RB_DrawCoronas"]
# Two entries, tess, source state, rgp, previous time, selection cursor, corona states, dx,
# identity, query sampler, technique selection, billboard and end surface.
RVAS = {
    "t6mp_msstore": [0x724AC0, 0x724C80, 0x283E660, 0x2C46840, 0x282E600, 0x2838AE4, 0x449ED08,
                     0x2838AF0, 0x27F1D80, 0x72B3E0, 0x724890, 0x73D610, 0x724430, 0x73D680],
    "t6zm_msstore": [0x722670, 0x722830, 0x283C6E0, 0x2C448C0, 0x282C680, 0x2836B64, 0x449CD90,
                     0x2836B70, 0x27EFE00, 0x728F90, 0x722440, 0x73B140, 0x721FE0, 0x73B1B0],
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name) for build, rvas in RVAS.items()
             for rva, name in zip(rvas[:2], NAMES, strict=True)]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE", "T6_STORE_ZM"] if build == "t6zm_msstore" else ["T6_STORE"]
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("corona_draw_probe.cpp", tmp, ["gfx_d3d/rb_corona_draw.cpp"], defines)
        rvas = (C.c_uint * 14)(*RVAS[build])
        for i, fn in enumerate((lib.IdentityHook, lib.QueriesHook, lib.TechniqueHook,
                                lib.BillboardHook, lib.EndHook), 9):
            replay.hook(mem, rvas[i], C.cast(fn, C.c_void_p).value)
        lib.CompareCoronas.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint]
        for seed in range(4096):
            failed = lib.CompareCoronas(mem.addr, rvas, seed)
            assert not failed, (build, seed, NAMES[failed - 1])


if __name__ == "__main__":
    main(sys.argv[1])
