"""Mantle animation threshold and turret deployment gates in the Store games."""
import ctypes as C
from pathlib import Path
import sys

import replay

NAMES = ["Mantle_DoAnim", "Mount_CanPlayerDeployTurret"]
# Functions, mantle transitions, animation threshold and weapon table.
RVAS = {
    "t6mp_msstore": (0x61B920, 0x61BA40, 0xD2E550, 0x43B1F80, 0x265D3B0),
    "t6zm_msstore": (0x61B170, 0x61B290, 0xD2C5D0, 0x43B0000, 0x265B430),
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name)
             for build, rvas in RVAS.items() for rva, name in zip(rvas, NAMES)]


def main(exe):
    build = Path(exe).stem
    rvas = RVAS[build]
    defines = ("T6_STORE", "T6_STORE_ZM") if build == "t6zm_msstore" else ("T6_STORE",)
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as image:
        sources = ["bgame/bg_mantle_store.cpp", "bgame/bg_weapons_ammo_store.cpp", "bgame/bg_weapons_def.cpp",
                   "bgame/bg_weapons_util.cpp", "bgame/bg_weapons_util_store.cpp", "universal/dvar.cpp"]
        lib = replay.build("mantle_weapon_probe.cpp", tmp, sources, defines)
        addresses = (C.c_uint * len(rvas))(*rvas)
        lib.CheckMount.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint]
        for seed in range(32768):
            failed = lib.CheckMount(image.addr, addresses, seed)
            assert not failed, (NAMES[failed - 1], seed)


if __name__ == "__main__":
    main(sys.argv[1])
