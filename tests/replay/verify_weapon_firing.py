"""Store mantle gates, charge-shot release, overheating and firing decisions."""
import ctypes as C
from pathlib import Path
import sys

import replay

NAMES = ["Mantle_IsWeaponEquipped", "ShouldFireChargeShotWeapon", "BG_PlayerWeaponOverheating",
         "BG_PlayerWeaponOverheatPercent", "BG_PlayerWeaponOverheatUpdate", "PM_Weapon_ShouldBeFiring"]
# Functions, weapon variants, then the dvars in weapon_firing_probe.cpp's globals order.
RVAS = {
    "t6mp_msstore": (0x61B8C0, 0x645DC0, 0x646A40, 0x646AC0, 0x646B30, 0x64B480, 0x265D3B0,
                     0x265CBB8, 0x265CA00, 0x265CA18, 0x265CBB0, 0x265CD00, 0x43B1F88, 0x265C978, 0x265CDA8),
    "t6zm_msstore": (0x61B110, 0x6439A0, 0x644640, 0x6446C0, 0x644730, 0x649040, 0x265B430,
                     0x265AC38, 0x265AA80, 0x265AA98, 0x265AC30, 0x265AD80, 0x43B0008, 0x265A9F8, 0x265AE28),
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name)
             for build, rvas in RVAS.items() for rva, name in zip(rvas, NAMES)]


def main(exe):
    build = Path(exe).stem
    rvas = RVAS[build]
    defines = ("T6_STORE", "T6_STORE_ZM") if build == "t6zm_msstore" else ("T6_STORE",)
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as image:
        sources = ["bgame/bg_weapons_def.cpp", "bgame/bg_weapons_util.cpp", "bgame/bg_weapons_util_store.cpp",
                   "bgame/bg_weapons_store.cpp", "bgame/bg_weapons_ammo_store.cpp", "bgame/bg_mantle_store.cpp",
                   "universal/dvar.cpp"]
        lib = replay.build("weapon_firing_probe.cpp", tmp, sources, defines)
        addresses = (C.c_uint * len(rvas))(*rvas)
        lib.CheckFiring.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint]
        for seed in range(65536):
            failed = lib.CheckFiring(image.addr, addresses, seed)
            assert not failed, (NAMES[failed - 1], seed)


if __name__ == "__main__":
    main(sys.argv[1])
