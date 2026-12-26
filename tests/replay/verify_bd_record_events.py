"""Record mixed events with a simulated task service. Exercise each failed pass, result setup and ownership."""
import ctypes as C
import itertools
import pathlib
import sys

import replay

RVA = {
    "t6mp_msstore": [0x7EFBC0, 0x80C5C0, 0x8031F0, 0x80E7F0, 0x80DFB0, 0x7F8890, 0x7F9040, 0x7D0300, 0x7EC030],
    "t6zm_msstore": [0x7ED700, 0x80A100, 0x800D30, 0x80C330, 0x80BAF0, 0x7F63D0, 0x7F6B80, 0x7CDE40, 0x7E9B70],
}
FUNCTIONS = [(b, f"{0x140000000 + row[0]:X}", "BdRecordEventsMixed") for b, row in RVA.items()]


def main(exe):
    build = pathlib.Path(exe).stem
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("bd_record_events_probe.cpp", tmp, ["demonware/bd_record_events.cpp"])
        entry, *calls = RVA[build]
        for pos, hook in zip(calls, [lib.Alloc, lib.Construct, lib.WriteCount, lib.Pad, lib.Init, lib.Start, lib.Log,
                                     lib.SetResult]):
            replay.hook(mem, pos, C.cast(hook, C.c_void_p).value)
        lib.RunRecord.argtypes = [C.c_void_p, C.c_uint, C.c_uint, C.c_uint, C.c_bool, C.c_void_p]
        lib.RunRecord.restype = None
        for args in itertools.product(range(6), range(5), (0, 1, 3), (False, True)):
            a, b = C.create_string_buffer(332), C.create_string_buffer(332)
            lib.RunRecord(replay.base_of(mem) + entry, *args, a)
            lib.RunRecord(None, *args, b)
            assert a.raw == b.raw and b"?" not in a.value, (args, a.raw, b.raw)
        print("180 mixed event cases passed")


if __name__ == "__main__":
    main(sys.argv[1])
