"""Replay the position cache across the Store handle limits and the 100-link traversal boundary."""
import ctypes as ct

import replay
from verify_cg_sound import HASHES, sound_defines

# Entry points, Com_Error, SND_GetNewNotify, SND_NotifyPush, frame, entState, entStateIndex.
BUILDS = {
    "t6mp_msstore": (0x56D810, 0x56D920, 0x56DA40, 0x39AEB0, 0x56F720, 0x56FA10, 0x24A35A0, 0x24ABF80, 0x24B1480),
    "t6zm_msstore": (0x56EB70, 0x56EC80, 0x56EDA0, 0x39B150, 0x570A80, 0x570D70, 0x24A1620, 0x24AA000, 0x24AF500),
    "t6sp_msstore": (0x4F7A80, 0x4F7B90, 0x4F7CB0, 0x363490, 0x4F9580, 0x4F9920, 0x2111CA0, 0x211A680, 0x211FB80),
}
FUNCTIONS = [(b, f"{0x140000000 + row[i]:X}", name) for b, row in BUILDS.items()
             for i, name in enumerate(("SND_FindEntState", "SND_GetEntPosition", "SNDL_SetEntState"))]


# Loop update, static sounds, stop, timer import, then the LoopState pointers.
LOOPS = {
    "t6mp_msstore": (0x56B6B0, 0x56AE90, 0x55E040, 0x8A7208, 0x24A3880, 0x24ABA80, 0x24F0338,
                     0x24A3588, 0x24A3598, 0x24B9CC8, 0x24A3678, 0x21E1B50),
    "t6zm_msstore": (0x56CA10, 0x56C1F0, 0x55F3A0, 0x8A5208, 0x24A1900, 0x24A9B00, 0x24EE3B8,
                     0x24A1608, 0x24A1618, 0x24B7D48, 0x24A16F8, 0x21DFBD0),
    "t6sp_msstore": (0x4F57A0, 0x4F4E80, 0x4E8330, 0, 0x2111F80, 0x211A180, 0x215EA38,
                     0x2111C88, 0x2111C98, 0x21283C8, 0x2111D78, 0x1D539A8),
}
FUNCTIONS += [(b, f"{0x140000000 + row[0]:X}", "SNDL_UpdateLoopingSounds") for b, row in LOOPS.items()]


def main(exe, build=None):
    build = build or exe.stem
    layout = BUILDS[build]
    limit = 1536 if build == "t6sp_msstore" else 1792
    with replay.tempdir() as tmp, replay.map_image(exe, HASHES[build]) as mem:
        lib = replay.build("snd_entstate_probe.cpp", tmp, ["sound/snd_entstate_store.cpp"], defines=sound_defines(build))
        for rva, name in zip(layout[3:6], ("error", "get", "push")):
            replay.hook(mem, rva, ct.cast(getattr(lib, name + "_hook"), ct.c_void_p).value)
        state = (ct.c_void_p * 3)(*(mem.addr + f for f in layout[6:]))
        for action, entry in enumerate(layout[:3]):
            for handle in (0, 0xFFF, 0xFFE, 0x80001, limit, limit + 1, 0xB042):
                for depth in (0, 1, 2, 100, 101, 102, 272):
                    for flags in range(8):
                        if lib.compare_entity(state, ct.c_void_p(mem.addr + entry), action, handle, depth, flags):
                            raise AssertionError(f"{build}: {action=} {handle=} {depth=} {flags=}")
        entry, static, stop, timer, *globals_ = LOOPS[build]
        replay.hook(mem, static, ct.cast(lib.static_hook, ct.c_void_p).value)
        replay.hook(mem, stop, ct.cast(lib.stop_hook, ct.c_void_p).value)
        if timer:
            replay.set_pointer(mem, timer, ct.cast(lib.counter_hook, ct.c_void_p).value)
        loops = (ct.c_void_p * len(globals_))(*(mem.addr + f for f in globals_))
        for flags in range(64):
            if lib.compare_loops(state, loops, ct.c_void_p(mem.addr + entry), flags):
                raise AssertionError(f"{build}: looping sounds {flags=}")
