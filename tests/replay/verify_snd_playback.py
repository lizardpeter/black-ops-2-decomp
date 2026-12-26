"""Replay playback allocation, dispatch and exhaustion on all Store builds."""
import ctypes as ct
import itertools

import replay

# Playback, bundle, internal play, Com_Error, then the five fields of State.
BUILDS = {
    "t6mp_msstore": (0x56CD10, 0x56CBC0, 0x56C8F0, 0x39AEB0, 0x24A3584, 0x24A3580, 0x24A35C0, 0x24BED98, 0x24BEDA0),
    "t6zm_msstore": (0x56E070, 0x56DF20, 0x56DC50, 0x39B150, 0x24A1604, 0x24A1600, 0x24A1640, 0x24BCE18, 0x24BCE20),
    "t6sp_msstore": (0x4F6F90, 0x4F6E40, 0x4F6B30, 0x363490, 0x2111C84, 0x2111C80, 0x2111CC0, 0x212D498, 0x212D4A0),
}
FUNCTIONS = [(build, f"{0x140000000 + offsets[i]:X}", name)
             for build, offsets in BUILDS.items() for i, name in enumerate(("SND_Playback", "SND_PlaybackBundle"))]
HASHES = {**replay.STORE_SHA256, "t6sp_msstore": "0404f79cb36394b14cfc3321b7aa126a08518531564fa042fc14b82debe45c89"}


def main(exe, build=None):
    build = build or exe.stem
    play, bundle, internal, error, *fields = BUILDS[build]
    defines = ["T6_STORE", "__int64=long long", "__declspec(x)="]
    if build != "t6mp_msstore":
        defines.append("T6_STORE_" + build[2:4].upper())
    with replay.tempdir() as tmp, replay.map_image(exe, HASHES[build]) as mem:
        lib = replay.build("snd_playback_probe.cpp", tmp, ["sound/snd_playback_store.cpp"], defines=defines)
        replay.hook(mem, internal, ct.cast(lib.play_hook, ct.c_void_p).value)
        replay.hook(mem, error, ct.cast(lib.error_hook, ct.c_void_p).value)
        state = (ct.c_void_p * len(fields))(*(mem.addr + f for f in fields))
        for which, entry in enumerate((play, bundle)):
            for flags, alias, counter in itertools.product(range(256), (0, 0xDEADBEEF), (-2, 0, 21, 0x7FFFFFFF)):
                if lib.compare(state, ct.c_void_p(mem.addr + entry), which, flags, ct.c_uint(alias), counter):
                    raise AssertionError(f"{build} {entry:X}: {flags=} {alias=} {counter=}")
