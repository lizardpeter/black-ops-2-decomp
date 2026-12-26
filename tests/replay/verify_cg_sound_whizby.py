"""Whizby replay from the client direction test through sphere clipping and crack/flight playback."""
import ctypes as ct
import itertools
import random

import replay
from verify_cg_sound import HASHES, sound_defines

# Client, SND_Whizby, path, water, handle, alias id, bank lookup, pick, play, cgArray, g_snd.init.
BUILDS = {
    "t6mp_msstore": (0x15F030, 0x56D530, 0x56D1D0, 0x38BAD0, 0x15E5E0, 0x571700, 0x562440, 0x55BD60,
                     0x56C8F0, 0xE53A20, 0x24A3584),
    "t6zm_msstore": (0x1621B0, 0x56E890, 0x56E530, 0x38BEA0, 0x161760, 0x572A60, 0x5637A0, 0x55D0C0,
                     0x56DC50, 0xE51AA0, 0x24A1604),
    "t6sp_msstore": (0x15AD30, 0x4F77A0, 0x4F7440, 0x356AD0, 0x15A5D0, 0x4FB610, 0x4EC720, 0x4E60E0,
                     0x4F6B30, 0x1E032E8, 0x2111C84),
}
FUNCTIONS = [(build, f"{0x140000000 + offsets[i]:X}", name)
             for build, offsets in BUILDS.items()
             for i, name in enumerate(("CG_SoundWhizby", "SND_Whizby", "SND_WhizbyPath"))]


def paths():
    for height, radius in itertools.product((0, 0.999999, 1, 1.000001, 10), (-1, 0, 1, 3, float("nan"))):
        yield (-2, height, 0, 2, height, 0, 0, 0, 0, radius)
    yield (0,) * 10
    rnd = random.Random(0x8C2210)
    for _ in range(5000):
        yield tuple(rnd.uniform(-500, 500) for _ in range(9)) + (rnd.uniform(-100, 600),)


def main(exe, build=None):
    build = build or exe.stem
    offsets = BUILDS[build]
    with replay.tempdir() as tmp, replay.map_image(exe, HASHES[build]) as mem:
        lib = replay.build("cg_sound_whizby_probe.cpp", tmp, ["cgame/cg_sound_whizby_store.cpp",
                           "sound/snd_whizby_store.cpp", "sound/snd_whizby_path_store.cpp", "sound/snd_bank_store.cpp"],
                           defines=sound_defines(build), fakes=["SND_BankAliasLookup"])
        for rva, name in zip(offsets[3:], ("water", "handle", "hash", "lookup", "pick", "play")):
            replay.hook(mem, rva, ct.cast(getattr(lib, name + "_hook"), ct.c_void_p).value)
        for i, values in enumerate(paths()):
            if lib.path(ct.c_void_p(mem.addr + offsets[2]), (ct.c_float * 10)(*values), i % 4):
                raise AssertionError(f"{build}: path {i} {values}")
        names = (None, b"", b"shot", b"a" * 127)
        cg, init = (ct.c_void_p(mem.addr + rva) for rva in offsets[-2:])
        for direct, flags, name, crack, distance in itertools.product(range(2), range(64), names, names[:3], (0, 6, 78, 65535)):
            values = (ct.c_float * 12)(-500, 10, 0, 1, 0, 0, 500, 10, 0, 1, 2, 3)
            if lib.compare(ct.c_void_p(mem.addr + offsets[direct]), cg, init, direct, flags, distance, name, crack, values):
                raise AssertionError(f"{build}: {direct=} {flags=} {name=} {crack=} {distance=}")
        for x, dx in itertools.product((-500, 0, 500), (-1, 0, 1, float("nan"))):
            values = (ct.c_float * 12)(x, 0, 0, dx, 0, 0, -x, 0, 0, 0, 0, 0)
            if lib.compare(ct.c_void_p(mem.addr + offsets[0]), cg, init, 0, 16, 50, b"shot", b"crack", values):
                raise AssertionError(f"{build}: direction guard {x=} {dx=}")
