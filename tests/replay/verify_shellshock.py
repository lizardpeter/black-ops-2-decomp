"""Store shellshock conversion, sprint time and shield hit encoding."""
import ctypes as C
from pathlib import Path
import sys

import replay

NAMES = ["BG_SetShellShockParmsFromDvars", "BG_GetMaxSprintTime", "EncodeShieldPosToSegment"]
# Functions, weapon table, default attachment, perk_sprintMultiplier, strncpy, atof, atoi and
# thirty shellshock dvars in the same order as the fields read in shellshock_probe.cpp.
RVAS = {
    "t6mp_msstore": (0x621FE0, 0x622AA0, 0x622EC0, 0x265D3B0, 0x265DBB0, 0x265CFC0, 0x8A8278, 0x8A7DD8, 0x8A7DC0,
                     0x265CB60, 0x265CAE0, 0x265C970, 0x265CC68, 0x265A870, 0x265A890, 0x265C958, 0x265A8E8,
                     0x265C990, 0x265CAA0, 0x265CB18, 0x265CBE8, 0x265C9D8, 0x265CD20, 0x265CB38, 0x265C9B8,
                     0x265CB88, 0x265CC98, 0x265CA28, 0x265A880, 0x265C9A8, 0x265CC00, 0x265C9E0, 0x265A8E0,
                     0x265C980, 0x265CC90, 0x265CA10, 0x265A8B8, 0x265C968, 0x265CBA8),
    "t6zm_msstore": (0x621840, 0x622300, 0x622720, 0x265B430, 0x265BC30, 0x265B040, 0x8A6278, 0x8A5DD8, 0x8A5DC0,
                     0x265ABE0, 0x265AB60, 0x265A9F0, 0x265ACE8, 0x26588F0, 0x2658910, 0x265A9D8, 0x2658968,
                     0x265AA10, 0x265AB20, 0x265AB98, 0x265AC68, 0x265AA58, 0x265ADA0, 0x265ABB8, 0x265AA38,
                     0x265AC08, 0x265AD18, 0x265AAA8, 0x2658900, 0x265AA28, 0x265AC80, 0x265AA60, 0x2658960,
                     0x265AA00, 0x265AD10, 0x265AA90, 0x2658938, 0x265A9E8, 0x265AC28),
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name)
             for build, rvas in RVAS.items() for rva, name in zip(rvas, NAMES)]


def main(exe):
    build = Path(exe).stem
    rvas = RVAS[build]
    defines = ("T6_STORE", "T6_STORE_ZM") if build == "t6zm_msstore" else ("T6_STORE",)
    defines += ("_atoi64=atoll", "_vsnprintf=vsnprintf")
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as image:
        sources = ["bgame/bg_misc_store.cpp", "bgame/bg_weapons_def.cpp", "bgame/bg_weapons_util.cpp",
                   "bgame/bg_weapons_util_store.cpp", "bgame/bg_weapons_store.cpp", "bgame/bg_perks_store.cpp",
                   "universal/dvar.cpp", "universal/q_shared.cpp"]
        lib = replay.build("shellshock_probe.cpp", tmp, sources, defines)
        for rva, hook in zip(rvas[6:9], (lib.Copy, lib.HostAtof, lib.HostAtoi)):
            replay.set_pointer(image, rva, C.cast(hook, C.c_void_p).value)
        addresses = (C.c_uint * len(rvas))(*rvas)
        lib.CheckShock.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint]
        for seed in range(16384):
            failed = lib.CheckShock(image.addr, addresses, seed)
            if failed >= 1000:
                raise AssertionError((NAMES[failed - 999], seed))
            assert not failed, (NAMES[0], seed, hex(failed - 1))


if __name__ == "__main__":
    main(sys.argv[1])
