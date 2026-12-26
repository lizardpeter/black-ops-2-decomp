"""Compare the complete play command and all call decisions, including the Campaign inlined fake-entity check."""
import ctypes as ct
import itertools

import replay
from verify_cg_sound import HASHES, sound_defines

# Entry, six hook sites, g_snd.init, UI flags, entity array, Campaign fake-entity bits.
BUILDS = {
    "t6mp_msstore": (0x56C8F0, 0x39AEB0, 0xA9960, 0x56E140, 0x15ED50, 0x15EE00, 0x56E1B0,
                     0x24A3584, 0xE61790, 0xE4F8E0, 0),
    "t6zm_msstore": (0x56DC50, 0x39B150, 0xA9960, 0x56F4A0, 0x161ED0, 0x161F80, 0x56F510,
                     0x24A1604, 0xE5F810, 0xE4D960, 0),
    "t6sp_msstore": (0x4F6B30, 0x363490, 0, 0x4F8100, 0, 0x15AB00, 0x4F8170,
                     0x2111C84, 0xBD2300, 0x1E032A8, 0x29E4060),
}
FUNCTIONS = [(build, f"{0x140000000 + offsets[0]:X}", "SND_PlayInternal") for build, offsets in BUILDS.items()]


def main(exe, build=None):
    build = build or exe.stem
    entry, *hooks = BUILDS[build]
    with replay.tempdir() as tmp, replay.map_image(exe, HASHES[build]) as mem:
        lib = replay.build("snd_play_internal_probe.cpp", tmp, ["sound/snd_play_internal_store.cpp"], defines=sound_defines(build))
        for rva, name in zip(hooks, ("error", "dedicated", "get", "inuse", "orientation", "push")):
            if rva:
                replay.hook(mem, rva, ct.cast(getattr(lib, name + "_hook"), ct.c_void_p).value)
        state = (ct.c_void_p * 4)(*(mem.addr + f if f else None for f in hooks[6:]))
        limit = 1536 if build == "t6sp_msstore" else 1792
        # The Com_Error hook returns. Keep invalid or reserved indices off the entity dereference path.
        for index in (0, 1023, 1024, 1025, 1056, limit - 1, limit, 4093, 4094, 4095):
            for flags, alias in itertools.product(range(64), (0, 0x89ABCDEF)):
                options = flags * 13 & 127
                if limit <= index < 4095:
                    options |= 1
                if lib.compare(state, ct.c_void_p(mem.addr + entry), ct.c_uint(alias), index, flags, options):
                    raise AssertionError(f"{build}: {index=} {alias=} {flags=} {options=}")
        for options in range(128):
            if lib.compare(state, ct.c_void_p(mem.addr + entry), 1234, 1025, 31, options):
                raise AssertionError(f"{build}: active source {options=}")
