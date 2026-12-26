"""Menu geometry, string interning, text motion and time-dependent indicators in all three Store builds."""
import ctypes as C
from pathlib import Path
import sys

import replay

NAMES = ("Item_GetCursorPosOffset", "Menu_UpdatePosition", "String_Alloc", "UI_GetBusyDotsIndicator",
         "LerpColor", "UI_FilterStringForButtonAnimation")
RVAS = {
    "t6mp_msstore": (0x43A150, 0x43A2E0, 0x43A560, 0x43ADE0, 0x4170A0, 0x3FF700),
    "t6zm_msstore": (0x43B500, 0x43B690, 0x43B910, 0x43C190, 0x4183C0, 0x4002A0),
    "t6sp_msstore": (0x3CD750, 0x3CD8E0, 0x3CDB60, 0x3CE130, 0x3A8590, 0x398E20),
}
# timeGetTime, clock initialized, sys_timeBase, tolower, Hunk_AllocAlign, g_strHandle, loc_language
HOOKS = {
    "t6mp_msstore": (0x8A7BA0, 0x449E974, 0x21E448C, 0x8A8298, 0x4656E0, 0x4125C30, 0x2121178),
    "t6zm_msstore": (0x8A5BA0, 0x449CA04, 0x21E250C, 0x8A6298, 0x4663D0, 0x4123CB0, 0x211F1F8),
    "t6sp_msstore": (0x738AE0, 0x4138A84, 0x1D55FD8, 0x739180, 0x3F4E20, 0x3ED7A40, 0x1C54608),
}
HASHES = {**replay.STORE_SHA256, "t6sp_msstore": "0404f79cb36394b14cfc3321b7aa126a08518531564fa042fc14b82debe45c89"}
FUNCTIONS = [(build, f"{0x140000000 + va:X}", name) for build, row in RVAS.items()
             for name, va in zip(NAMES, row, strict=True)]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE"]
    if build != "t6mp_msstore":
        defines.append("T6_STORE_" + build[2:4].upper())
    with replay.tempdir() as tmp, replay.map_image(exe, HASHES[build]) as mem:
        lib = replay.build("ui_utils_probe.cpp", tmp, ["ui/ui_utils_store.cpp", "ui/ui_shared_store.cpp",
                                                       "ui/ui_main_store.cpp"], defines)
        lib.UiUtilsHook.restype = C.c_void_p
        lib.UiUtilsCheck.argtypes = [C.c_void_p, C.c_int, C.c_uint, C.c_void_p, C.c_void_p]
        clock, initialized, base, lower, alloc, table, language = HOOKS[build]
        replay.set_pointer(mem, clock, lib.UiUtilsHook(0))
        replay.set_pointer(mem, lower, lib.UiUtilsHook(1))
        replay.hook(mem, alloc, lib.UiUtilsHook(2))
        mem[initialized:initialized + 4] = (1).to_bytes(4, "little")
        mem[base:base + 4] = bytes(4)
        for op, rva in enumerate(RVAS[build]):
            for seed in range(4096):
                assert lib.UiUtilsCheck(mem.addr + rva, op, seed, mem.addr + table, mem.addr + language), (NAMES[op], seed)
            print(NAMES[op], "4096 inputs identical", flush=True)


if __name__ == "__main__":
    main(sys.argv[1])
