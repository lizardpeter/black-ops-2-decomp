"""Event object lifetime, vtable slots and byte buffer operations, including partial reads and writes."""
import ctypes as C
import pathlib
import sys

import replay

NAMES = ["BdConstructTaskResult", "BdDestroyTaskResult", "BdConstructEventLog", "BdConstructEventInfo",
         "BdDestroyEventInfo", "BdDeleteEventInfo", "BdEventInfoSizeOf", "BdEventInfoDeserialize",
         "BdEventInfoSerialize"]
RVA = {
    "t6mp_msstore": [0x7EB260, 0x7EB270, 0x7EAB20, 0x7EFDD0, 0x7EFE00, 0x7EFE10, 0x1F6AE0, 0x7EFE70, 0x7EFF10],
    "t6zm_msstore": [0x7E8DA0, 0x7E8DB0, 0x7E8660, 0x7ED910, 0x7ED940, 0x7ED950, 0x1F8730, 0x7ED9B0, 0x7EDA50],
}
TABLES = {"t6mp_msstore": (0x8C4300, 0x8C54E8), "t6zm_msstore": (0x8C2300, 0x8C34E8)}
HOOKS = {
    "t6mp_msstore": [0x80C600, 0x80DE10, 0x80D680, 0x80D5A0, 0x80DB40, 0x80E7F0, 0x80E150, 0x80E0E0, 0x80E560],
    "t6zm_msstore": [0x80A140, 0x80B950, 0x80B1C0, 0x80B0E0, 0x80B680, 0x80C330, 0x80BC90, 0x80BC20, 0x80C0A0],
}
FUNCTIONS = [(build, f"{0x140000000 + pos:X}", name) for build, row in RVA.items() for pos, name in zip(row, NAMES)]


def main(exe):
    build = pathlib.Path(exe).stem
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("bd_event_info_probe.cpp", tmp, ["demonware/bd_event_log.cpp"])
        base = replay.base_of(mem)
        tables = [base + x for x in TABLES[build]]
        hooks = [lib.FreeHook, lib.ReadInt, lib.ReadFlag, lib.ReadBlob, lib.ReadString, lib.WriteInt, lib.WriteFlag,
                 lib.WriteBlob, lib.WriteString]
        for pos, hook in zip(HOOKS[build], hooks):
            replay.hook(mem, pos, C.cast(hook, C.c_void_p).value)
        lib.Probe.argtypes = [C.c_void_p, C.c_int, C.c_void_p, C.c_void_p, C.c_uint, C.c_void_p]
        lib.Probe.restype = None
        for op, pos in enumerate(RVA[build]):
            for seed in range(160):
                a, b = C.create_string_buffer(84), C.create_string_buffer(84)
                lib.Probe(base + pos, op, *tables, seed, a)
                lib.Probe(None, op, *tables, seed, b)
                assert a.raw == b.raw, (NAMES[op], seed, a.raw, b.raw)
        print(f"{len(NAMES) * 160} event object cases passed")


if __name__ == "__main__":
    main(sys.argv[1])
