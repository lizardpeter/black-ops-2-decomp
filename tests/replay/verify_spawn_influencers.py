"""Remove influencers from empty through full lists, with and without spawn debugging."""
import ctypes as C
from pathlib import Path
import struct

import replay

RVAS = {"t6mp_msstore": (0x2FD490, 0x3E49810), "t6zm_msstore": (0x2FD670, 0x3E47890)}
FUNCTIONS = [(build, f"{0x140000000 + entry:X}", "SpawnSystem_RemoveInfluencerFromList")
             for build, (entry, _) in RVAS.items()]


def main(exe):
    build = Path(exe).stem
    entry, system = RVAS[build]
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as image:
        lib = replay.build("spawn_influencers_probe.cpp", tmp, ["game_mp/g_spawnsystem_mp_store.cpp"])
        # Follow the memmove call to its six-byte import thunk and supply the Windows ABI implementation.
        call = entry + 0x7F
        assert image[call] == 0xE8
        thunk = call + 5 + struct.unpack_from("<i", image.view, call + 1)[0]
        assert image[thunk:thunk + 2] == b"\xff\x25"
        slot = thunk + 6 + struct.unpack_from("<i", image.view, thunk + 2)[0]
        replay.set_pointer(image, slot, C.cast(lib.Move, C.c_void_p).value)
        lib.CheckRemoval.argtypes = [C.c_void_p, C.c_void_p]
        result = lib.CheckRemoval(image.addr + entry, image.addr + system)
        assert result == 0, (build, result - 1)


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
