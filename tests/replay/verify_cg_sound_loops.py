"""Loop batch boundaries, unavailable sound commands, and animation-script alias dispatch."""
import ctypes as ct
import itertools

import replay
from verify_cg_sound import HASHES, sound_defines

# Flush, pump, alias, get, push, handle, play, memcpy IAT and the five State globals.
BUILDS = {
    "t6mp_msstore": (0x15E9C0, 0x15EA70, 0x15EB10, 0x56E140, 0x56E1B0, 0x15E5E0, 0x15E6D0, 0x8A7A60,
                     0x24A3584, 0x3C08D34, 0x3C0A5B0, 0xE61790, 0xE53A20),
    "t6zm_msstore": (0x161B40, 0x161BF0, 0x161C90, 0x56F4A0, 0x56F510, 0x161760, 0x161850, 0x8A5A60,
                     0x24A1604, 0x3C06DB4, 0x3C08630, 0xE5F810, 0xE51AA0),
    "t6sp_msstore": (0x15A950, 0x15AA00, 0x15AAB0, 0x4F8100, 0x4F8170, 0x15A5D0, 0x15A6B0, 0x738988,
                     0x2111C84, 0x34CD2D8, 0x34CEAF0, 0xBD2300, 0x1E032E8),
}
FUNCTIONS = [(build, f"{0x140000000 + offsets[i]:X}", name)
             for build, offsets in BUILDS.items()
             for i, name in enumerate(("CG_FlushLoops", "CG_PumpEntityLoopSound", "CG_PlayAnimScriptSoundAlias"))]


def main(exe, build=None):
    build = build or exe.stem
    offsets = BUILDS[build]
    with replay.tempdir() as tmp, replay.map_image(exe, HASHES[build]) as mem:
        lib = replay.build("cg_sound_loops_probe.cpp", tmp, ["cgame/cg_sound_loops_store.cpp"], defines=sound_defines(build))
        for rva, name in zip(offsets[3:], ("get", "push", "handle", "play")):
            replay.hook(mem, rva, ct.cast(getattr(lib, name + "_hook"), ct.c_void_p).value)
        replay.set_pointer(mem, offsets[7], ct.cast(lib.copy_hook, ct.c_void_p).value)
        state = (ct.c_void_p * 5)(*(mem.addr + rva for rva in offsets[8:]))
        for which, entry in enumerate(offsets[:3]):
            for count, flags, alias, fade in itertools.product(range(6), range(16), (0, 0xF00D1234), (-1, 0, 32767)):
                if lib.compare(state, ct.c_void_p(mem.addr + entry), which, count, flags, ct.c_uint(alias), fade):
                    raise AssertionError(f"{build} {entry:X}: {count=} {flags=} {alias=} {fade=}")
