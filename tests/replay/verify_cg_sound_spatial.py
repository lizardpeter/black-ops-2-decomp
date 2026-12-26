"""Fake entity lifetimes, linked and unlinked sound sources, and optional velocity."""
import ctypes as ct
import itertools

import replay
from verify_cg_sound import HASHES

# In-use, orientation, entity array, client globals, fake bits, parent lookup, trajectory, axis.
BUILDS = {
    "t6mp_msstore": (0x15ED50, 0x15EE00, 0xE4F8E0, 0xE53A20, 0x2C66100, 0xBE7E0, 0x61F900, 0x464D00),
    "t6zm_msstore": (0x161ED0, 0x161F80, 0xE4D960, 0xE51AA0, 0x2C64180, 0xBF4C0, 0x61F160, 0x4659F0),
    "t6sp_msstore": (None, 0x15AB00, 0x1E032A8, 0x1E032E8, None, None, 0x99F40, 0x3F4520),
}
FUNCTIONS = [(build, f"{0x140000000 + offsets[i]:X}", name)
             for build, offsets in BUILDS.items()
             for i, name in enumerate(("CG_SoundEntInUse", "CG_GetSoundEntityOrientation")) if offsets[i]]


def main(exe, build=None):
    build = build or exe.stem
    in_use, orientation, entities, globals_, bits, parent, trajectory, axis = BUILDS[build]
    defines = ["T6_STORE"] + (["T6_STORE_" + build[2:4].upper()] if build != "t6mp_msstore" else [])
    with replay.tempdir() as tmp, replay.map_image(exe, HASHES[build]) as mem:
        lib = replay.build("cg_sound_spatial_probe.cpp", tmp, ["cgame/cg_sound_spatial_store.cpp"], defines=defines)
        for rva, name in ((0xA9960, "dedicated"), (parent, "parent"), (trajectory, "trajectory"), (axis, "axis")):
            if parent or name in ("trajectory", "axis"):
                replay.hook(mem, rva, ct.cast(getattr(lib, name + "_hook"), ct.c_void_p).value)
        lib.setup(*(ct.c_void_p(mem.addr + rva) if rva else None for rva in (entities, globals_, bits)))
        if in_use:
            for index, packed, marked in itertools.product((0, 1022, 1023, *range(1024, 1792)), range(4), range(2)):
                if lib.in_use(ct.c_void_p(mem.addr + in_use), index, packed, marked):
                    raise AssertionError(f"{build}: in-use {index=} {packed=} {marked=}")
        types = [*range(17), 255]
        for flags, prev, nxt in itertools.product(range(16 if parent else 32), types, types):
            if lib.orientation(ct.c_void_p(mem.addr + orientation), flags, prev, nxt):
                raise AssertionError(f"{build}: orientation {flags=} {prev=} {nxt=}")
