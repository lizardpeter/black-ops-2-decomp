"""Compare localized text lookups, fallback buffers and menu conversion substitutions."""
import ctypes as C
import sys
from pathlib import Path

import replay

NAMES = ("UI_SafeTranslateString", "UI_ReplaceConversions")
RVAS = {
    "t6mp_msstore": (0x3FF450, 0x3FF7F0),
    "t6zm_msstore": (0x3FFFF0, 0x400390),
    "t6sp_msstore": (0x398B70, 0x398F10),
}
# Static buffer and dvars, then code targets and CRT imports.
LAYOUT = {
    "t6mp_msstore": ((0x44D68B0, 0x2121160, 0x2121158), (0x3E8C90, 0x39AEB0, 0x3FF700),
                     (0x8A79E0, 0x8A79F0, 0x8A8288, 0x8A8210, 0x8A7DC0)),
    "t6zm_msstore": ((0x44D4920, 0x211F1E0, 0x211F1D8), (0x3E8E60, 0x39B150, 0x4002A0),
                     (0x8A59E0, 0x8A59F0, 0x8A6288, 0x8A6210, 0x8A5DC0)),
    "t6sp_msstore": ((0x417AD90, 0x1C946A0, 0x1C94698), (0x38D6C0, 0x363490, 0x398E20),
                     (0x7389D0, 0x7389D8, 0x739168, 0x739130, 0x738D10)),
}
HASHES = {**replay.STORE_SHA256, "t6sp_msstore": "0404f79cb36394b14cfc3321b7aa126a08518531564fa042fc14b82debe45c89"}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name) for build, row in RVAS.items()
             for name, rva in zip(NAMES, row, strict=True)]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE", "_atoi64=atoll", "_vsnprintf=vsnprintf"]
    if build != "t6mp_msstore":
        defines.append("T6_STORE_" + build[2:4].upper())
    with replay.tempdir() as tmp, replay.map_image(exe, HASHES[build]) as mem:
        lib = replay.build("ui_localization_probe.cpp", tmp, ["ui/ui_localization_store.cpp", "universal/q_shared.cpp"], defines)
        lib.CheckTranslate.argtypes = [C.c_void_p] * 4 + [C.c_uint]
        lib.CheckConversions.argtypes = [C.c_void_p, C.c_uint]
        data, hooks, imports = LAYOUT[build]
        for rva, target in zip(hooks, (lib.Lookup, lib.Error, lib.Filter), strict=True):
            replay.hook(mem, rva, C.cast(target, C.c_void_p).value)
        for rva, target in zip(imports, (lib.Clear, lib.Find, lib.Compare, lib.Digit, lib.ToInt), strict=True):
            replay.set_pointer(mem, rva, C.cast(target, C.c_void_p).value)
        for op, rva in enumerate(RVAS[build]):
            fn = lib.CheckConversions if op else lib.CheckTranslate
            extra = [] if op else [mem.addr + x for x in data]
            for seed in range(8192):
                assert not fn(mem.addr + rva, *extra, seed), (NAMES[op], seed)
            print(NAMES[op], "8192 inputs identical", flush=True)


if __name__ == "__main__":
    main(sys.argv[1])
