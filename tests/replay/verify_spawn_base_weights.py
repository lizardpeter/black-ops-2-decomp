"""Spawn base weights for entity angles, fixed yaw and mixed team masks."""
import ctypes as C
from pathlib import Path

import replay

BUILDS = {
    "t6mp_msstore": (0x2FD050, 0x3E49810, 0x1DEB320, 0x870BC2, 0x890DA3, 0x890D60),
    "t6zm_msstore": (0x2FD230, 0x3E47890, 0x1DE93A0, 0x86E6B2, 0x88E893, 0x88E850),
}
FUNCTIONS = [(build, f"{0x140000000 + row[0]:X}", "SpawnSystem_SetPointsBaseWeight")
             for build, row in BUILDS.items()]


def main(exe):
    build = Path(exe).stem
    entry, system, entities, *calls = BUILDS[build]
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as image:
        lib = replay.build("spawn_base_weights_probe.cpp", tmp, ["game_mp/g_spawnsystem_mp_store.cpp"])
        for name, rva in zip(("Cos", "Pair", "Single"), calls):
            replay.hook(image, rva, C.cast(getattr(lib, name), C.c_void_p).value)
        lib.CheckWeights.argtypes = [C.c_void_p] * 3
        result = lib.CheckWeights(image.addr + entry, image.addr + system, image.addr + entities)
        assert result == 0, (build, result)


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
