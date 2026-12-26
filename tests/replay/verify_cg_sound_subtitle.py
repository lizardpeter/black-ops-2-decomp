"""Subtitle notification with the Store width dvars, localization guards, and fixed minimum duration."""
import ctypes as ct
import itertools

import replay
from verify_cg_sound import sound_defines

# Entry, lookup, error, va, add line, atoi IAT, enter and leave IAT, followed by the fields of State.
BUILDS = {
    "t6mp_msstore": (0x15EB60, 0x3E8C90, 0x39AEB0, 0x472000, 0x1A0F20, 0x8A7DC0, 0x8A72F0, 0x8A72F8,
                     0x1F0492C, 0xE53A20, 0xA53D88, 0x1EF91E0, 0xE53B70, 0xE4BAC0, 0xD78668, 0x2121160, 0x2121158, 0x3C133F0),
    "t6zm_msstore": (0x161CE0, 0x3E8E60, 0x39B150, 0x472CF0, 0x1A3D90, 0x8A5DC0, 0x8A52F0, 0x8A52F8,
                     0x1F029AC, 0xE51AA0, 0xA51D88, 0x1EF7260, 0xE51BF0, 0xE49B40, 0xD766E8, 0x211F1E0, 0x211F1D8, 0x3C11470),
}
FUNCTIONS = [(build, f"{0x140000000 + offsets[0]:X}", "CG_SubtitleSndLengthNotify") for build, offsets in BUILDS.items()]


def main(exe):
    build = exe.stem
    entry, *offsets = BUILDS[build]
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("cg_sound_subtitle_probe.cpp", tmp, ["cgame/cg_sound_subtitle_store.cpp", "universal/dvar.cpp"],
                           defines=sound_defines(build))
        for rva, name in zip(offsets, ("lookup", "error", "format", "line")):
            replay.hook(mem, rva, ct.cast(getattr(lib, name + "_hook"), ct.c_void_p).value)
        for rva, name in zip(offsets[4:], ("atoi", "lock", "lock")):
            replay.set_pointer(mem, rva, ct.cast(getattr(lib, name + "_hook"), ct.c_void_p).value)
        state = (ct.c_void_p * 10)(*(mem.addr + rva for rva in offsets[7:]))
        times = (-1, 0, 1, 2999, 3000, 3001, 0x7FFFFFFF)
        keys = (None, b"", b"a", b"^7color", b"KEY")
        for flags, time, key in itertools.product((1, 2, 4, 8, *range(0, 512, 16)), times, keys):
            if lib.compare(state, ct.c_void_p(mem.addr + entry), time, key, flags, 6, ct.c_float(1.75)):
                raise AssertionError(f"{build}: {flags=} {time=} {key=}")
        for width, aspect in itertools.product((0, 1, 2, 6, 7, 8), (1.0, 4 / 3, 1.333334, 16 / 9, float("nan"))):
            if lib.compare(state, ct.c_void_p(mem.addr + entry), 9100, b"KEY", 16, width, ct.c_float(aspect)):
                raise AssertionError(f"{build}: {width=} {aspect=}")
