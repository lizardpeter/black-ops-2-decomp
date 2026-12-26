"""Check server refresh timing, date text, dirty flags and display list handling."""
import ctypes as C
import sys
from pathlib import Path

import replay

NAMES = ("UI_StartServerRefresh", "UI_BuildServerDisplayList")
RVAS = {
    "t6mp_msstore": (0x416260, 0x415C00),
    "t6zm_msstore": (0x4175C0, 0x416F60),
    "t6sp_msstore": (0x3A7840, 0x3A7160),
}
# Status, cls, UI info, running total, client states, net source, MOTD, refresh dvars, atoi and time.
LAYOUT = {
    "t6mp_msstore": (0x213C908, 0x2CB7C80, 0x21214C0, 0x44D7670, 0x1EF91E0, 0x2155CF8, 0xE61C08, 0x2121410, 0x8A7DC0, 0x8A8308),
    "t6zm_msstore": (0x213A988, 0x2CB5D00, 0x211F540, 0x44D56E0, 0x1EF7260, 0x2153D78, 0xE5FC88, 0x211F490, 0x8A5DC0, 0x8A6308),
    "t6sp_msstore": (0x1CB3C28, 0x27F6480, 0x1C948E0, 0x417B5E0, 0x1C14EE8, 0x1CCDEC0, 0xBD2320, 0x1C94868, 0x738D10, 0x7391F8),
}
HOOKS = {
    "t6mp_msstore": (0x466390, 0x3FF450, 0x472000, 0x46D180, 0x1BEA90, 0x1BF1E0, 0x392490, 0x42DF40, 0x1BEAF0, 0x472180, 0x1BF010),
    "t6zm_msstore": (0x467080, 0x3FFFF0, 0x472CF0, 0x46DE70, 0x1C04F0, 0x1C0C40, 0x392860, 0x42F260, 0x1C0550, 0x472E70, 0x1C0A70),
    "t6sp_msstore": (0x3F56D0, 0x398B70, 0x401430, 0x3FC1E0, 0, 0x45E920, 0x35CC10, 0x3C1AE0, 0x45C4B0, 0x4015B0, 0x45E6D0),
}
HASHES = {**replay.STORE_SHA256, "t6sp_msstore": "0404f79cb36394b14cfc3321b7aa126a08518531564fa042fc14b82debe45c89"}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name) for build, row in RVAS.items()
             for name, rva in zip(NAMES, row, strict=True)]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE", "_atoi64=atoll", "_vsnprintf=vsnprintf"]
    if build != "t6mp_msstore":
        defines.append("T6_STORE_" + build[2:4].upper())
    sources = ["ui/ui_server_refresh_store.cpp", "ui/ui_server_list_store.cpp", "qcommon/com_clients.cpp",
               "universal/dvar.cpp", "universal/q_shared.cpp"]
    with replay.tempdir() as tmp, replay.map_image(exe, HASHES[build]) as mem:
        lib = replay.build("ui_server_refresh_probe.cpp", tmp, sources, defines, fakes=["va", "Info_ValueForKey"])
        lib.CheckRefresh.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_void_p, C.c_uint, C.c_uint]
        layout = (C.c_uint * 8)(*LAYOUT[build][:8])
        replay.set_pointer(mem, LAYOUT[build][-2], C.cast(lib.ToInt, C.c_void_p).value)
        replay.set_pointer(mem, LAYOUT[build][-1], C.cast(lib.Time, C.c_void_p).value)
        hooks = (lib.LocalTime, lib.Translate, lib.Format, lib.Set, lib.Reset, lib.Mark,
                 lib.Execute, lib.Select, lib.Info, lib.Value, lib.Compare)
        for rva, target in zip(HOOKS[build], hooks, strict=True):
            if rva:
                replay.hook(mem, rva, C.cast(target, C.c_void_p).value)
        for op, rva in enumerate(RVAS[build]):
            for seed in range(4096):
                diff = lib.CheckRefresh(mem.addr, layout, mem.addr + rva, op, seed)
                assert not diff, (NAMES[op], seed, diff)
            print(NAMES[op], "4096 inputs identical", flush=True)


if __name__ == "__main__":
    main(sys.argv[1])
