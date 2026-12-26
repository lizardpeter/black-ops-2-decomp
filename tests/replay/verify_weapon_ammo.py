"""Player ammunition and shared caps in Store MP and Zombies."""
import ctypes as C
from pathlib import Path
import sys

import replay

NAMES = ["BG_GetAmmoPlayerMax", "BG_GetMaxPickupableAmmo", "BG_GetTotalAmmoReserve", "BG_WeaponAmmo",
         "PM_WeaponUseAmmo"]
# Five queries/mutations, bg_weaponVariantDefs, bg_sharedAmmoCaps, then the four hooks.
RVAS = {
    "t6mp_msstore": (0x652700, 0x652860, 0x652B10, 0x652D70, 0x6531D0, 0x265D3B0, 0x43BE740,
                     0x651CD0, 0x651D50, 0x65B6C0, 0x653380),
    "t6zm_msstore": (0x64FF20, 0x650080, 0x650330, 0x650590, 0x6509F0, 0x265B430, 0x43BC7C0,
                     0x64F4F0, 0x64F570, 0x658DB0, 0x650BA0),
}
INDEX_NAMES = ["BG_SetupWeaponAttachmentsAmmoIndexes", "BG_SetupWeaponAttachmentsClipIndexes"]
# Attachment setup, bg_weapAmmoTypes, bg_weapClips and their counts.
INDEX_RVAS = {
    "t6mp_msstore": (0x651E10, 0x6522E0, 0x43BDF40, 0x43BEF60, 0x43BDD2C, 0x43BEF40),
    "t6zm_msstore": (0x64F630, 0x64FB00, 0x43BBFC0, 0x43BCFE0, 0x43BBDAC, 0x43BCFC0),
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name)
             for build, rvas in RVAS.items() for rva, name in zip(rvas, NAMES)]
FUNCTIONS += [(build, f"{0x140000000 + rva:X}", name)
              for build, rvas in INDEX_RVAS.items() for rva, name in zip(rvas, INDEX_NAMES)]


def main(exe):
    build = Path(exe).stem
    rvas = RVAS[build]
    defines = ("T6_STORE", "T6_STORE_ZM") if build == "t6zm_msstore" else ("T6_STORE",)
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as image:
        lib = replay.build("weapon_ammo_probe.cpp", tmp, ["bgame/bg_weapons_ammo_store.cpp"], defines,
                           fakes=("BG_GetWeaponForAmmoClip", "BG_GetWeaponForAmmoPool", "BG_GetClipSize"))
        for rva, hook in zip(rvas[7:], (lib.ClipHook, lib.PoolHook, lib.AltHook, lib.SizeHook)):
            replay.hook(image, rva, C.cast(hook, C.c_void_p).value)
        addresses = (C.c_uint * len(rvas))(*rvas)
        lib.CheckAmmo.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint]
        for seed in range(16384):
            failed = lib.CheckAmmo(replay.base_of(image), addresses, seed)
            assert not failed, (NAMES[failed - 1], seed)
        indexes = (C.c_uint * len(INDEX_RVAS[build]))(*INDEX_RVAS[build])
        lib.CheckAttachmentIndexes.argtypes = lib.CheckAmmo.argtypes
        for seed in range(4096):
            failed = lib.CheckAttachmentIndexes(image.addr, indexes, seed)
            assert not failed, (INDEX_NAMES[failed - 1], seed)


if __name__ == "__main__":
    main(sys.argv[1])
