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
PRESENTATION = ["BG_TracerType", "BG_GetAttachmentAnimationOverrideMask", "BG_GetADSDofStartEnd",
                "BG_GetOverriddenSound", "BG_GetOverriddenEffect", "BG_GetLeftHandIK", "BG_GetLeftHandProneIK"]
# The seven queries, bg_weaponVariantDefs and SND_FindAliasId.
PRESENTATION_RVAS = {
    "t6mp_msstore": (0x659940, 0x659A60, 0x65A9B0, 0x65AAF0, 0x65AC90, 0x65CC80, 0x65CD90, 0x265D3B0, 0x571700),
    "t6zm_msstore": (0x657030, 0x657150, 0x6580A0, 0x6581E0, 0x658380, 0x65A370, 0x65A480, 0x265B430, 0x572A60),
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name)
             for build, rvas in RVAS.items() for rva, name in zip(rvas, NAMES)]
FUNCTIONS += [(build, f"{0x140000000 + rva:X}", name)
              for build, rvas in PRESENTATION_RVAS.items() for rva, name in zip(rvas, PRESENTATION)]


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
        visuals = PRESENTATION_RVAS[build]
        replay.hook(image, visuals[-1], C.cast(lib.AliasHook, C.c_void_p).value)
        addresses = (C.c_uint * len(visuals))(*visuals)
        lib.CheckVisuals.argtypes = lib.CheckOverrides.argtypes
        for seed in range(16384):
            failed = lib.CheckVisuals(image.addr, addresses, seed)
            assert not failed, (PRESENTATION[failed - 1], seed)


if __name__ == "__main__":
    main(sys.argv[1])
