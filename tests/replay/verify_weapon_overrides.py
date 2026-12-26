"""Weapon attachment overrides for Store multiplayer and Zombies."""
import ctypes as C
from pathlib import Path
import sys

import replay

NAMES = ["BG_IsSharedAmmo", "BG_IsSegmentedReload", "BG_GetMMSMaxDist", "BG_IsAltWeaponAdsOnly",
         "BG_GetADSTransTimeScales", "BG_GetFirstRaiseTime", "BG_GetAltDropTime", "BG_GetReloadAmmoAdd",
         "BG_GetOverlayMaterial", "BG_IsBaseWeaponAttachmentDisabled", "BG_IsBaseWeaponClipAttachmentDisabled",
         "BG_GetClipWorldModel", "BG_IsOverridingBaseWeaponAttachmentOffsets"]
# The queries in order, then bg_weaponVariantDefs.
RVAS = {
    "t6mp_msstore": (0x65A6E0, 0x65A7C0, 0x65A8D0, 0x65B8C0, 0x65BA60, 0x65C170, 0x65C350, 0x65C440,
                     0x65C600, 0x65C900, 0x65C9E0, 0x65CAC0, 0x65CBA0, 0x265D3B0),
    "t6zm_msstore": (0x657DD0, 0x657EB0, 0x657FC0, 0x658FB0, 0x659150, 0x659860, 0x659A40, 0x659B30,
                     0x659CF0, 0x659FF0, 0x65A0D0, 0x65A1B0, 0x65A290, 0x265B430),
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name)
             for build, rvas in RVAS.items() for rva, name in zip(rvas, NAMES)]


def main(exe):
    build = Path(exe).stem
    rvas = RVAS[build]
    defines = ("T6_STORE", "T6_STORE_ZM") if build == "t6zm_msstore" else ("T6_STORE",)
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as image:
        lib = replay.build("weapon_overrides_probe.cpp", tmp, ["bgame/bg_weapons_def.cpp", "bgame/bg_weapons_util.cpp",
                                                               "bgame/bg_weapons_util_store.cpp"], defines)
        addresses = (C.c_uint * len(rvas))(*rvas)
        lib.CheckOverrides.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint]
        for seed in range(16384):
            failed = lib.CheckOverrides(image.addr, addresses, seed)
            assert not failed, (NAMES[failed - 1], seed)


if __name__ == "__main__":
    main(sys.argv[1])
