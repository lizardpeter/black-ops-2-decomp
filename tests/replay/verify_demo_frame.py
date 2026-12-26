"""Frame replay including the clock, fades, input, clip time, jumps, file sharing and stream retries."""
import ctypes as C
import struct

import replay

FUNCTIONS = [("t6mp_msstore", "1405D9F80", "Demo_Frame"), ("t6zm_msstore", "1405D95F0", "Demo_Frame")]
# demo, file, task, download, code time scale, lobby, primary, client states, pause and retry interval.
GLOBALS = [
    (0x1425A3280, 0x14438BBC0, 0x14438BBD0, 0x1426568D0, 0x143F81E28, 0x142D72DE0,
     0x140A53D88, 0x141EF91E0, 0x1425A3268, 0x142656540),
    (0x1425A1300, 0x144389C40, 0x144389C50, 0x142654950, 0x143F7FEA8, 0x142D70E60,
     0x140A51D88, 0x141EF7260, 0x1425A12E8, 0x1426545C0),
]
HOOKS = {
    "HookDemo_ActivateInformationScreen": (0x5E14E0, 0x5E0C40),
    "HookDemo_SetDefaultClient": (0x5E0620, 0x5DFD80),
    "HookDemo_HandleHoldInput": (0x5F0870, 0x5F0780),
    "HookDemo_OpenDollyCamMarkerPopUp": (0x5F6F80, 0x5F6E80),
    "HookDemo_UpdateLockOnCameraHighlight": (0x5D1F70, 0x5D1540),
    "HookDemo_HighlightReelUpdate": (0x21C750, 0x21E1B0),
    "Jump": (0x5E0F10, 0x5E0670),
    "HookCbuf_AddText": (0x391460, 0x391830),
    "HookLiveFileshare_DownloadSummary": (0x5804B0, 0x581660),
    "HookLiveFileshare_UpdateSlots": (0x57E8F0, 0x57FAA0),
    "Ready": (0x57C6B0, 0x57D860),
    "HookDemo_DownloadFile": (0x5DDA10, 0x5DD080),
    "HookDemo_DownloadNextFileSegment": (0x5DD700, 0x5DCD70),
}


def main(exe):
    i = next(i for i, row in enumerate(FUNCTIONS) if row[0] == exe.stem)
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[exe.stem]) as mem:
        lib = replay.build("demo_frame_probe.cpp", tmp,
                           ["demo/demo_frame.cpp", "qcommon/com_clients.cpp", "universal/dvar.cpp"],
                           defines=("T6_STORE", "_WIN64") + (("T6_STORE_ZM",) if i else ()))
        for name, pair in HOOKS.items():
            replay.hook(mem, pair[i], C.cast(getattr(lib, name), C.c_void_p).value)
        for hook, pair in [(lib.Clock, (0x8A7BA0, 0x8A5BA0)), (lib.Parse, (0x8A7DC0, 0x8A5DC0))]:
            replay.set_pointer(mem, pair[i], C.cast(hook, C.c_void_p).value)
        struct.pack_into("<i", mem.view, (0x449E974, 0x449CA04)[i], 1)
        struct.pack_into("<i", mem.view, (0x21E448C, 0x21E250C)[i], 100)
        addresses = (C.c_uint64 * 11)(int(FUNCTIONS[i][1], 16), *GLOBALS[i])
        for seed in range(8192):
            a, b = (C.c_int * 128)(), (C.c_int * 128)()
            lib.FrameRun(addresses, seed, a)
            lib.FrameRun(None, seed, b)
            assert bytes(a) == bytes(b), (seed, a[:60], b[:60])
