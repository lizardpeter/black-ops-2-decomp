"""Listener pose, team, ADS/menu ducking and contextual stance in the command stream."""
import ctypes as ct
import itertools

import replay
from verify_cg_sound import HASHES, sound_defines

# Update, context, error, dedicated, hash, duck, get, push and the eight State fields.
BUILDS = {
    "t6mp_msstore": (0x15F2F0, 0x56CF80, 0x39AEB0, 0xA9960, 0x571700, 0x562880, 0x56E140, 0x56E1B0,
                     0x24A3584, 0x24A3580, 0x21E2464, 0x24A35A8, 0xE53A20, 0xE61794, 0x212560C, 0x24A35D0),
    "t6zm_msstore": (0x162470, 0x56E2E0, 0x39B150, 0xA9960, 0x572A60, 0x563BE0, 0x56F4A0, 0x56F510,
                     0x24A1604, 0x24A1600, 0x21E04E4, 0x24A1628, 0xE51AA0, 0xE5F814, 0x212368C, 0x24A1650),
    "t6sp_msstore": (0x15B020, 0x4F7200, 0x363490, 0, 0x4FB610, 0x4EC9B0, 0x4F8100, 0x4F8170,
                     0x2111C84, 0x2111C80, 0xBCDC19, 0x2111CA8, 0x1E032E8, 0xBD2304, 0x1C98A34, 0x2111CD0),
}
FUNCTIONS = [(build, f"{0x140000000 + offsets[i]:X}", name)
             for build, offsets in BUILDS.items() for i, name in enumerate(("CG_SoundUpdateListeners", "SND_SetContext"))]


def main(exe, build=None):
    build = build or exe.stem
    update, context, *offsets = BUILDS[build]
    with replay.tempdir() as tmp, replay.map_image(exe, HASHES[build]) as mem:
        lib = replay.build("cg_sound_listener_probe.cpp", tmp, ["cgame/cg_sound_listener_store.cpp",
                           "sound/snd_context_store.cpp"], defines=sound_defines(build))
        for rva, name in zip(offsets, ("error", "dedicated", "hash", "duck", "get", "push")):
            if rva:
                replay.hook(mem, rva, ct.cast(getattr(lib, name + "_hook"), ct.c_void_p).value)
        state = (ct.c_void_p * 8)(*(mem.addr + f for f in offsets[6:]))
        for flags, stance, aim in itertools.product(range(128), (0, 4, 8, 12), (0.0, 0.1, 0.100001, float("nan"))):
            for failures in (0, 1, 2, 4, 8, 15):
                if lib.compare(state, ct.c_void_p(mem.addr + update), 0, flags, failures, stance, ct.c_float(aim), 0):
                    raise AssertionError(f"{build}: {flags=} {stance=} {aim=} {failures=}")
        for flags, value, table, failures in itertools.product(range(256), range(5), range(4), range(2)):
            # A bypassed type check with a non-empty value requires readable driver data (B0761).
            if flags & 12 and value and table > 1:
                continue
            if lib.compare(state, ct.c_void_p(mem.addr + context), 1, flags, failures, value, ct.c_float(0), table):
                raise AssertionError(f"{build}: {flags=} {value=} {table=} {failures=}")
