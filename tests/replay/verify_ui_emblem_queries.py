"""Replay emblem labels, filter masks, IDs and clan identity command arguments."""
import ctypes as C
import sys
from pathlib import Path

import replay

NAMES = ("UI_EmblemGetLayerName", "UI_EmblemGetFilterCount", "UI_EmblemGetFilterIconID", "UI_EmblemSetClanIdentity_f")
RVAS = {
    "t6mp_msstore": (0x3EF6E0, 0x3EF750, 0x3EF7E0, 0x3F1E30),
    "t6zm_msstore": (0x3EF890, 0x3EF900, 0x3EF990, 0x3F1FD0),
}
# s_emblem, va, BG_EmblemsGetResults, UI_EmblemPool_Get, _atoi64, s_emblemSet.
LAYOUT = {
    "t6mp_msstore": (0x40A2730, 0x472000, 0x611520, 0x3EE0B0, 0x8A7E18, 0x4391668),
    "t6zm_msstore": (0x40A07B0, 0x472CF0, 0x610F00, 0x3EE260, 0x8A5E18, 0x438F6E8),
}
FUNCTIONS = [(b, f"{0x140000000 + rva:X}", n) for b, row in RVAS.items()
             for n, rva in zip(NAMES, row, strict=True)]


def main(exe):
    build = Path(exe).stem
    if build not in RVAS:
        return
    defines = ["T6_STORE"] + (["T6_STORE_ZM"] if build == "t6zm_msstore" else [])
    sources = ["ui/ui_emblem_queries_store.cpp", "bgame/bg_emblems_store.cpp", "qcommon/cmd.cpp"]
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("ui_emblem_queries_probe.cpp", tmp, sources, defines)
        lib.EmblemHook.restype = C.c_void_p
        lib.CheckEmblem.argtypes = [C.c_void_p, C.c_void_p, C.c_uint, C.c_uint]
        layers, *hooks = LAYOUT[build]
        for i, rva in enumerate(hooks):
            (replay.hook if i < 3 else replay.set_pointer)(mem, rva, lib.EmblemHook(i))
        assert not lib.EmblemStart()
        try:
            for op, rva in enumerate(RVAS[build]):
                for seed in range(8192):
                    diff = lib.CheckEmblem(mem.addr + rva, mem.addr + layers, op, seed)
                    assert not diff, (NAMES[op], seed, diff)
                print(NAMES[op], "8192 inputs identical", flush=True)
        finally:
            assert not lib.EmblemEnd()


if __name__ == "__main__":
    main(sys.argv[1])
