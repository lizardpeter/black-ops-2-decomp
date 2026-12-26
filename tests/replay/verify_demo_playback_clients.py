"""Replay Store client selection, entity masking and player tagging with the original footer and clip layouts.

The two images have independent addresses. Both run their own Demo_GetPlayerXUID during default selection.
Observe dvar writes and visibility calls, passing the same visible client set to both. Tag lists fit their
30 slots and explicit default clients have footer entries.
"""
import ctypes as C
import pathlib
import sys

import replay

NAMES = ("Demo_TagPlayers", "Demo_PopulateClipPlayerTags", "Demo_GetPlayerXUID", "Demo_SetDefaultClient",
         "Demo_ShouldEntityBeVisibleToClient")
TARGETS = {
    "t6mp_msstore": (0x5DF560, 0x5E24D0, 0x5E0940, 0x5E0620, 0x5E0970),
    "t6zm_msstore": (0x5DEBD0, 0x5E1C30, 0x5E00A0, 0x5DFD80, 0x5E00D0),
}
FUNCTIONS = [(build, f"{0x140000000 + addr:X}", name)
             for build, addresses in TARGETS.items() for addr, name in zip(addresses, NAMES)]
# Com_IsDedicatedServer, CG_CanSeeFriendlyHead, Dvar_SetIntFromSource, atoi IAT
HOOKS = {
    "t6mp_msstore": (0x0A9960, 0x0D8460, 0x46CDF0, 0x8A7DC0),
    "t6zm_msstore": (0x0A9960, 0x0DA210, 0x46DAE0, 0x8A5DC0),
}
# demo, demo_client, cgArray, cg_entitiesArray, clients, cl_maxLocalClients, clientGameStates, s_winUserData
GLOBALS = {
    "t6mp_msstore": (0x25A3280, 0x25A3240, 0xE53A20, 0xE4F8E0, 0xE61BF8, 0xE5CA9C, 0x1EF91E0, 0x3051578),
    "t6zm_msstore": (0x25A1300, 0x25A12C0, 0xE51AA0, 0xE4D960, 0xE5FC78, 0xE5AB1C, 0x1EF7260, 0x304F5F8),
}


def main(exe):
    build = pathlib.Path(exe).stem
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as image:
        lib = replay.build("demo_playback_clients_probe.cpp", tmp,
                           ("demo/demo_playback_clients.cpp", "qcommon/com_clients.cpp", "universal/dvar.cpp"),
                           defines=("T6_STORE", "_WIN64"))
        lib.DemoClientHook.restype = C.c_void_p
        lib.DemoClientRun.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_void_p, C.c_uint, C.c_uint]
        lib.DemoClientRun.restype = C.c_char_p
        for i, addr in enumerate(HOOKS[build]):
            (replay.hook if i < 3 else replay.set_pointer)(image, addr, lib.DemoClientHook(i))
        offsets = (C.c_uint * len(GLOBALS[build]))(*GLOBALS[build])
        for op, (addr, cases) in enumerate(zip(TARGETS[build], (128, 48, 16, 240, 256))):
            for seed in range(cases):
                error = lib.DemoClientRun(image.addr, offsets, image.addr + addr, op, seed)
                assert error is None, (build, NAMES[op], seed, error)
            print(f"{build} {NAMES[op]}: {cases} cases identical", flush=True)


if __name__ == "__main__":
    main(sys.argv[1])
