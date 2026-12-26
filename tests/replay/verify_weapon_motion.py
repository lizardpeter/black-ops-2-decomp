"""Weapon posture and sway during movement, including sprint recovery and attachment overrides."""
import ctypes as C
from pathlib import Path
import sys

import replay

NAMES = ["BG_CalculateWeaponMovement_Base_Internal_WeaponState", "BG_CalculateWeaponMovement_Base_Internal_Movement",
         "BG_CalculateWeaponMovement_Base", "BG_CalculateWeaponMovement_Sway"]
# Functions, weapons, default attachment, sprint multiplier, mantle duration and trig helpers.
RVAS = {
    "t6mp_msstore": (0x65E7C0, 0x65EAD0, 0x65EF00, 0x65F300, 0x265D3B0, 0x265DBB0, 0x265CFF8,
                     0x61B9C0, 0x890DA3, 0x890D60),
    "t6zm_msstore": (0x65BEB0, 0x65C1C0, 0x65C5F0, 0x65C9F0, 0x265B430, 0x265BC30, 0x265B078,
                     0x61B210, 0x88E893, 0x88E850),
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name)
             for build, rvas in RVAS.items() for rva, name in zip(rvas, NAMES)]


def main(exe):
    build = Path(exe).stem
    rvas = RVAS[build]
    defines = ("T6_STORE", "T6_STORE_ZM") if build == "t6zm_msstore" else ("T6_STORE",)
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as image:
        sources = ["bgame/bg_weapons_view_store.cpp", "bgame/bg_weapons_def.cpp", "bgame/bg_weapons_util.cpp",
                   "bgame/bg_weapons_util_store.cpp", "bgame/bg_weapons_store.cpp", "bgame/bg_mantle_store.cpp",
                   "bgame/bg_perks_store.cpp", "universal/com_math.cpp", "universal/com_anglevectors_store.cpp",
                   "universal/dvar.cpp"]
        lib = replay.build("weapon_motion_probe.cpp", tmp, sources, defines)
        replay.hook(image, rvas[7], C.cast(lib.Duration, C.c_void_p).value)
        addresses = (C.c_uint * len(rvas))(*rvas)
        lib.CheckMotion.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint]
        for seed in range(32768):
            failed = lib.CheckMotion(image.addr, addresses, seed)
            assert not failed, (NAMES[failed // 1000 - 1], seed, hex(failed % 1000))


if __name__ == "__main__":
    main(sys.argv[1])
