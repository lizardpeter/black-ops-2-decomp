"""Store MP post-match flush policy, including the UTC adjustment and invalid DDL paths."""
import ctypes as C
import itertools
import struct
import sys

import replay

FUNCTIONS = [("t6mp_msstore", "14057C1A0", "eventAccumulator::canFlush")]


def dvar(value):
    obj = C.create_string_buffer(96)
    if value is None:
        return None
    if isinstance(value, bytes):
        obj[64:64 + len(value) + 1] = value + b"\0"
        struct.pack_into("<i4xQ", obj, 24, 8, C.addressof(obj) + 64)
    elif isinstance(value, float):
        struct.pack_into("<i4xf", obj, 24, 2, value)
    else:
        struct.pack_into("<i4xi", obj, 24, 1 if isinstance(value, bool) else 6, value)
    return obj


def main(exe):
    with replay.tempdir() as tmp, replay.map_image(exe) as mem:
        lib = replay.build("event_flush_probe.cpp", tmp, ["live/live_eventaccumulator_store.cpp"])
        base = replay.base_of(mem)
        ptr = C.c_void_p
        lib.CheckFlush.argtypes = [ptr, ptr, ptr, ptr, C.c_bool, C.c_int, C.c_bool, C.c_int, C.c_uint, ptr, ptr]
        lib.CheckFlush.restype = C.c_int
        for pos, hook in ((0x8A7DC0, lib.AtoiHook), (0x8A8308, lib.TimeHook)):
            replay.set_pointer(mem, pos, C.cast(hook, ptr).value)
        for pos, hook in ((0x5A4780, lib.ReadyHook), (0x520FC0, lib.LookupHook), (0x5202C0, lib.ReadHook)):
            replay.hook(mem, pos, C.cast(hook, ptr).value)
        count = 0
        for toggle, delay, writing, ready, synced, mode, elapsed in itertools.product(
                (None, False, True, b"1"), (None, False, True, 10, 10.9, b"10"), (0, 1), (0, 1),
                (0, 1), range(6), (-1, 0, 1, 9, 10, 11)):
            a, b = dvar(toggle), dvar(delay)
            replay.set_pointer(mem, 0x2581760, C.addressof(a) if a else 0)
            replay.set_pointer(mem, 0x2581768, C.addressof(b) if b else 0)
            mem[0x42732F7] = synced
            offset = (-3600, 0, 120)[(count // 4) % 3]
            struct.pack_into("<i", mem.view, 0x4275934, offset)
            log = C.create_string_buffer(128)
            struct.pack_into("<i", log, 0, count % 4)
            log[0x35] = writing
            orig, ours = [lib.CheckFlush(fn, log, a, b, synced, offset, ready, mode, 100000 + offset - elapsed,
                                         base + 0x3EC3ED0, base + 0x3EC46D8)
                          for fn in (base + 0x57C1A0, None)]
            assert orig == ours, (toggle, delay, writing, ready, synced, mode, elapsed, orig, ours)
            count += 1
        print(f"{count} post-match flush checks passed")


if __name__ == "__main__":
    main(sys.argv[1])
