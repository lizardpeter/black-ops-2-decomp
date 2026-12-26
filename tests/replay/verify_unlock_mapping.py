"""Build unlock mappings from sparse, missing and repeated lists of groups."""
import ctypes as C
from pathlib import Path

import replay

# Entry, shared data, memset IAT slot, asset lookup, va, row lookup, begin, thread info, parse, group lookup.
TARGETS = {
    "t6mp_msstore": (0xB3E60, 0x3BFAE00, 0x8A79E0, 0x4669C0, 0x472000, 0x466470, 0x470F80, 0x470E90, 0x4713B0, 0x636190),
    "t6zm_msstore": (0xB4640, 0x3BF8E80, 0x8A59E0, 0x4676B0, 0x472CF0, 0x467160, 0x471C70, 0x471B80, 0x4720A0, 0x635B60),
}
FUNCTIONS = [(build, f"{0x140000000 + data[0]:X}", "BG_UnlockablesBuildUnlockMapping")
             for build, data in TARGETS.items()]


def main(exe):
    build = Path(exe).stem
    entry, shared, fill, *hooks = TARGETS[build]
    defines = ("T6_STORE", "T6_STORE_ZM") if build == "t6zm_msstore" else ("T6_STORE",)
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as image:
        lib = replay.build("unlock_mapping_probe.cpp", tmp, ["bgame/bg_unlockable_items_store.cpp"], defines)
        replay.set_pointer(image, fill, C.cast(lib.Fill, C.c_void_p).value)
        for address, hook in zip(hooks, (lib.Asset, lib.Format, lib.Lookup, lib.Begin, lib.Thread, lib.Parse, lib.Group)):
            replay.hook(image, address, C.cast(hook, C.c_void_p).value)
        lib.CheckMapping.argtypes = [C.c_void_p, C.c_void_p]
        result = lib.CheckMapping(image.addr + entry, image.addr + shared)
        assert not result, (build, result)


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
