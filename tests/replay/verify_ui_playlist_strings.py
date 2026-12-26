"""Playlist string pool, escaped newlines, language fallback and direct-to-store text."""
import ctypes as C
import sys
from pathlib import Path

import replay

NAMES = ("Playlist_Strdup", "Playlist_Strdup_Newline", "Playlist_GetLanguage", "Playlist_ParseStringOnLine")
RVAS = {
    "t6mp_msstore": (0x40AD70, 0x40AE10, 0x40AFD0, 0x40B050),
    "t6zm_msstore": (0x40BFD0, 0x40C070, 0x40C230, 0x40C2B0),
    "t6sp_msstore": (0x39F360, 0x39F400, 0x39F5C0, 0x39F640),
}
# String pool, used bytes, loc_language, g_languages, atoi, parser state, Com_ParseExt, Com_Error.
LAYOUT = {
    "t6mp_msstore": (0x4109060, 0x40AC60C, 0x2121178, 0xA6AA20, 0x8A7DC0, 0x470E90, 0x4713B0, 0x39AEB0),
    "t6zm_msstore": (0x41070E0, 0x40AA68C, 0x211F1F8, 0xA68A50, 0x8A5DC0, 0x471B80, 0x4720A0, 0x39B150),
    "t6sp_msstore": (0x3EBB5B0, 0x3E5EB5C, 0x1C54608, 0x8C2620, 0x738D10, 0x4002C0, 0x4007E0, 0x363490),
}
HASHES = {**replay.STORE_SHA256, "t6sp_msstore": "0404f79cb36394b14cfc3321b7aa126a08518531564fa042fc14b82debe45c89"}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name) for build, row in RVAS.items()
             for name, rva in zip(NAMES, row, strict=True)]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE", "_atoi64=atoll", "_vsnprintf=vsnprintf"]
    if build != "t6mp_msstore":
        defines.append("T6_STORE_" + build[2:4].upper())
    sources = ["ui/ui_playlist_strings_store.cpp", "universal/dvar.cpp"]
    with replay.tempdir() as tmp, replay.map_image(exe, HASHES[build]) as mem:
        lib = replay.build("ui_playlist_strings_probe.cpp", tmp, sources, defines)
        lib.CheckPlaylist.argtypes = [C.c_void_p] * 5 + [C.c_uint, C.c_uint]
        data = [mem.addr + x for x in LAYOUT[build][:4]]
        atoi, *hooks = LAYOUT[build][4:]
        replay.set_pointer(mem, atoi, C.cast(lib.ToInt, C.c_void_p).value)
        for rva, target in zip(hooks, (lib.Thread, lib.Parse, lib.Error), strict=True):
            replay.hook(mem, rva, C.cast(target, C.c_void_p).value)
        for op, rva in enumerate(RVAS[build]):
            for seed in range(4096):
                diff = lib.CheckPlaylist(mem.addr + rva, *data, op, seed)
                assert not diff, (NAMES[op], seed, diff)
            print(NAMES[op], "4096 inputs identical", flush=True)


if __name__ == "__main__":
    main(sys.argv[1])
