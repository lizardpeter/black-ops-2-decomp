"""Full weapon names with attachment selectors, invalid attachments, and truncation at 1023."""
import ctypes as C
from pathlib import Path

import replay

# Entry, bg_weaponVariantDefs, s_attachmentNames.
TARGETS = {
    "t6mp_msstore": (0x651AB0, 0x265D3B0, 0xD31F50),
    "t6zm_msstore": (0x64F2D0, 0x265B430, 0xD2FFD0),
}
FUNCTIONS = [(build, f"{0x140000000 + data[0]:X}", "BG_GetWeaponName") for build, data in TARGETS.items()]


def main(exe):
    build = Path(exe).stem
    defines = ("T6_STORE", "T6_STORE_ZM") if build == "t6zm_msstore" else ("T6_STORE",)
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as image:
        lib = replay.build("weapon_name_probe.cpp", tmp, ["bgame/bg_weapons_name_store.cpp",
                           "bgame/bg_weapons_def.cpp", "bgame/bg_weapons_attachment_store.cpp"], defines)
        lib.CheckName.argtypes = [C.c_void_p] * 3
        result = lib.CheckName(*(image.addr + rva for rva in TARGETS[build]))
        assert not result, (build, result)


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
