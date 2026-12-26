"""Unlockable item and gun level ordering, including tied keys and all loadout slots."""
import ctypes as C
from pathlib import Path

import replay

TARGETS = {
    "t6mp_msstore": (0x635440, 0x635460, 0x635480, 0x636290),
    "t6zm_msstore": (0x634E10, 0x634E30, 0x634E50, 0x635C60),
}
NAMES = ("BG_UnlockablesCompareItemsBySortKey", "BG_UnlockablesIsGrenadeOrEquipment",
         "BG_UnlockablesIsPrimaryOrSecondary", "BG_UnlockablesCompareGunLevelRows")
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name)
             for build, rvas in TARGETS.items() for rva, name in zip(rvas, NAMES)]


def main(exe):
    build = Path(exe).stem
    defines = ("T6_STORE", "T6_STORE_ZM") if build == "t6zm_msstore" else ("T6_STORE",)
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as image:
        lib = replay.build("unlockable_sort_probe.cpp", tmp, ["bgame/bg_unlockable_items_mp_store.cpp"], defines)
        lib.CheckSort.argtypes = [C.c_void_p] * 4
        result = lib.CheckSort(*(image.addr + rva for rva in TARGETS[build]))
        assert not result, (build, NAMES[result - 1])


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
