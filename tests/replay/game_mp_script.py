"""Shared argument and error hooks for the Store server script functions."""
import ctypes as C
from pathlib import Path

import replay

# Method column, then level, g_entities, gScrVmPub and gScrVarPub.
GLOBALS = {
    "t6mp_msstore": (1, 0x1D05980, 0x1DEB320, 0x2483EF0, 0x2483E00),
    "t6zm_msstore": (2, 0x1D03A00, 0x1DE93A0, 0x2481F70, 0x2481E80),
}
HOOKS = [
    ("Integer", 0x51C9A0, 0x51DB30),
    ("Number", 0x51CCE0, 0x51DE70),
    ("String", 0x51CDD0, 0x51DF60),
    ("Vector", 0x51D0D0, 0x51E260),
    ("Team", 0x513230, 0x5143C0),
    ("Reference", 0x51D310, 0x51E4A0),
    ("Clear", 0x513100, 0x514290),
    ("Message", 0x51DD10, 0x51EEA0),
    ("Error", 0x513010, 0x5141A0),
]


def functions(methods):
    return [(build, f"{0x140000000 + row[args[0]]:X}", row[0])
            for build, args in GLOBALS.items() for row in methods]


def check(exe, methods, probe, sources, hooks=(), data=(), fakes=()):
    build = Path(exe).stem
    column, *offsets = GLOBALS[build]
    offsets.extend(row[column - 1] for row in data)
    defines = ("T6_STORE", "T6_STORE_ZM") if build == "t6zm_msstore" else ("T6_STORE",)
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as image:
        lib = replay.build(probe, tmp, sources, defines, fakes=fakes)
        for row in (*HOOKS, *hooks):
            replay.hook(image, row[column], C.cast(getattr(lib, row[0]), C.c_void_p).value)
        lib.CheckScript.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.POINTER(C.c_uint)]
        rvas = (C.c_uint * len(methods))(*(row[column] for row in methods))
        result = lib.CheckScript(image.addr, (C.c_uint * len(offsets))(*offsets), rvas)
        assert not result, (build, methods[result // 1000 - 1][0], result % 1000)
