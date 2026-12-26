"""File share page boundaries, task failures and the Store MP and Zombies leaderboard IDs."""
import ctypes as C
from pathlib import Path

import replay

NAMES = ["GetStats", "GetVoteStats", "GetVoteStatsFailure", "GetViewStatsFailure", "GetSlotDataSuccess",
         "GetSlotDataFailure", "GetSlotData", "GetViewStatsSuccess"]
RVAS = {
    "t6mp_msstore": [0x57E5E0, 0x57E740, 0x57E4E0, 0x57E5C0, 0x57E7B0, 0x57E810, 0x57E830, 0x57E500],
    "t6zm_msstore": [0x57F790, 0x57F8F0, 0x57F690, 0x57F770, 0x57F960, 0x57F9C0, 0x57F9E0, 0x57F6B0],
}
HOOKS = {"t6mp_msstore": [0x220E90, 0x4680F0, 0x5A99D0, 0x57E2E0],
         "t6zm_msstore": [0x2228F0, 0x468DE0, 0x5A88B0, 0x57F490]}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", "LiveFileshare_" + name)
             for build, rvas in RVAS.items() for rva, name in zip(rvas, NAMES, strict=True)]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE"] + (["T6_STORE_ZM"] if build == "t6zm_msstore" else [])
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("live_fileshare_probe.cpp", tmp, ["live/live_fileshare_store.cpp"], defines)
        for rva, hook in zip(HOOKS[build], (lib.Read, lib.Create, lib.Listing, lib.Sort), strict=True):
            replay.hook(mem, rva, C.cast(hook, C.c_void_p).value)
        lib.FileShareRun.argtypes = [C.c_void_p, C.c_void_p, C.c_int, C.c_uint]
        for op, rva in enumerate(RVAS[build]):
            for seed in range(2304):
                diff = lib.FileShareRun(mem.addr, mem.addr + rva, op, seed)
                assert not diff, (NAMES[op], seed, diff - 1)
