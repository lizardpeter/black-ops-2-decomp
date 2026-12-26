"""Exercise every notification kind and the calls from the game-thread dispatcher."""
import ctypes as ct

import replay
from verify_cg_sound import HASHES, sound_defines
from verify_snd_play_internal import BUILDS as PLAY

# Entry, atoi IAT, subtitle, va, reliable command, then globals in the probe's State after PLAY's entity globals.
BUILDS = {
    "t6mp_msstore": (0x56F790, 0x8A7DC0, 0x15EB60, 0x472000, 0x1B3B60,
                     0xA53D88, 0x1F048F0, 0x24BED98, 0x24BEDA0, 0x24F0360),
    "t6zm_msstore": (0x570AF0, 0x8A5DC0, 0x161CE0, 0x472CF0, 0x1B6990,
                     0xA51D88, 0x1F02970, 0x24BCE18, 0x24BCE20, 0x24EE3E0),
    "t6sp_msstore": (0x4F95F0, 0x738D10, 0x454910, 0x401430, 0x4593D0,
                     0x8A1A04, 0x1C1D070, 0x212D498, 0x212D4A0, 0x215EA60,
                     0x1C1CFEC, 0x1E032E8, 0x1C14EE8, 0x1E03330, 0x1E030B0, 0x1E030A8),
}
FUNCTIONS = [(b, f"{0x140000000 + row[0]:X}", "SND_NotifyProcess") for b, row in BUILDS.items()]


def main(exe, build=None):
    build = build or exe.stem
    entry, atoi, subtitle, fmt, reliable, *fields = BUILDS[build]
    with replay.tempdir() as tmp, replay.map_image(exe, HASHES[build]) as mem:
        lib = replay.build("snd_notify_probe.cpp", tmp, ["sound/snd_notify_store.cpp"], defines=sound_defines(build))
        replay.set_pointer(mem, atoi, ct.cast(lib.atoi_hook, ct.c_void_p).value)
        hooks = (*PLAY[build][2:7], subtitle, fmt, reliable)
        for rva, name in zip(hooks, ("dedicated", "get", "inuse", "orientation", "push", "subtitle", "format", "reliable")):
            if rva:
                replay.hook(mem, rva, ct.cast(getattr(lib, name + "_hook"), ct.c_void_p).value)
        fields = [*PLAY[build][7:], *fields]
        state = (ct.c_void_p * len(fields))(*(mem.addr + f if f else None for f in fields))
        for kind in range(8):
            for flags in range(128):
                for index in (0, 1023, 1024, 1025, 1535) if kind == 1 else (17,):
                    for length in (-1, 0, 2999, 3000, 3001) if kind in (2, 3, 4) else (317,):
                        if lib.compare(state, ct.c_void_p(mem.addr + entry), kind, flags, index, length):
                            raise AssertionError(f"{build}: {kind=} {flags=} {index=} {length=}")
