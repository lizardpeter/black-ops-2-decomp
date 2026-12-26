"""Compare Store item contact and eligibility with the original, including alternative ammo pools."""
import ctypes as C
from pathlib import Path
import sys

import replay

NAMES = ["BG_PlayerTouchesItem", "WeaponEntCanBeGrabbed", "BG_CanItemBeGrabbed"]
# Functions, throwback_enabled, bg_weaponVariantDefs, bg_weaponAttachmentDefault.
RVAS = {
    "t6mp_msstore": (0x61F520, 0x61F5E0, 0x61F870, 0x1F04998, 0x265D3B0, 0x265DBB0),
    "t6zm_msstore": (0x61ED80, 0x61EE40, 0x61F0D0, 0x1F02A18, 0x265B430, 0x265BC30),
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name)
             for build, rvas in RVAS.items() for rva, name in zip(rvas, NAMES)]


def main(exe):
    build = Path(exe).stem
    rvas = RVAS[build]
    defines = ("T6_STORE", "T6_STORE_ZM") if build == "t6zm_msstore" else ("T6_STORE",)
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as image:
        sources = ["bgame/bg_misc_store.cpp", "bgame/bg_weapons_def.cpp", "bgame/bg_weapons_util.cpp",
                   "bgame/bg_weapons_util_store.cpp", "bgame/bg_weapons_store.cpp", "bgame/bg_weapons_ammo_store.cpp",
                   "bgame/bg_perks_store.cpp", "universal/dvar.cpp"]
        lib = replay.build("pickup_probe.cpp", tmp, sources, defines)
        addresses = (C.c_uint * len(rvas))(*rvas)
        lib.CheckPickup.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint]
        for seed in range(32768):
            failed = lib.CheckPickup(image.addr, addresses, seed)
            assert not failed, (NAMES[failed - 1], seed)


if __name__ == "__main__":
    main(sys.argv[1])
