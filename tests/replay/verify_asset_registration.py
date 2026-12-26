"""Store fastfile registrations, including missing assets, empty names and precache alignment."""
import ctypes as C
import itertools
from pathlib import Path

import replay

NAMES = ("Material_RegisterHandle", "R_RegisterLightDef", "Hunk_AllocXModelPrecache", "Hunk_AllocXAnimTreePrecache",
         "CG_RegisterImpactEffects_FastFile", "CM_LoadMapData_FastFile", "Com_LoadWorld_FastFile",
         "UI_LoadMenus_FastFile", "DestructibleDefPrecache_FastFile", "PhysPreset_Register_FastFile",
         "Tracer_Register_FastFile", "BG_LoadWeaponVariantDef_FastFile")
RVAS = {
    "t6mp_msstore": (0x71A4E0, 0x725760, 0x109920, 0x4A4C40, 0x0DE950, 0x382E60, 0x393DE0, 0x439D60,
                     0x4BD5D0, 0x4DB8C0, 0x4E8F10, 0x651A00),
    "t6zm_msstore": (0x718090, 0x723310, 0x10C0D0, 0x4A58D0, 0x0E0940, 0x383230, 0x3941B0, 0x43B110,
                     0x4BE2D0, 0x4DC5B0, 0x4E9CB0, 0x64F220),
}
HOOKS = {"t6mp_msstore": (0x212150, 0x4656E0), "t6zm_msstore": (0x213CF0, 0x4663D0)}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name)
             for build, rvas in RVAS.items() for rva, name in zip(rvas, NAMES, strict=True)]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE", "T6_STORE_ZM"] if build == "t6zm_msstore" else ["T6_STORE"]
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("asset_registration_probe.cpp", tmp, ["database/db_asset_registration_store.cpp"], defines)
        for rva, hook in zip(HOOKS[build], (lib.FindAsset, lib.Allocate), strict=True):
            replay.hook(mem, rva, C.cast(hook, C.c_void_p).value)
        lib.CheckRegistration.restype = C.c_bool
        lib.CheckRegistration.argtypes = [C.c_void_p, C.c_int, C.c_char_p, C.c_int, C.c_bool, C.c_int, C.c_bool]
        for op, rva in enumerate(RVAS[build]):
            for args in itertools.product((b"", b"model", b"menu/foo", b"X" * 511),
                                          (-1, 0, 1, 4, 7, 32, 255, 0x7FFFFFFF), (False, True),
                                          (-1, 0, 75, -2147483648), (False, True)):
                assert lib.CheckRegistration(mem.addr + rva, op, *args), (NAMES[op], args)
