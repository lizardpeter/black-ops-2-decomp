"""Player animation snapshots in Store MP and ZM, plus ZM actor and corpse snapshots."""
import ctypes as C
import pathlib
import random
import sys

import replay

NAMES = ["Demo_ReadCustomSnapshotInformation", "Demo_WriteCustomSnapshotInformation",
         "Demo_WriteCustomSnapshotInformation_Actors"]
ENTRIES = {"t6mp_msstore": (0x5E3000, 0x5E2CD0), "t6zm_msstore": (0x5E2E10, 0x5E2AE0, 0x5E2430)}
FUNCTIONS = [(build, f"{0x140000000 + address:X}", name)
             for build, entries in ENTRIES.items() for address, name in zip(entries, NAMES)]
# demo, cg_entitiesArray, clientObjMap, objBuf, g_xAnimInfo, MSG_ReadBit, MSG_ReadBits, MSG_WriteBits.
# ZM also needs cgArray, cgsArray and aiIndexMap.
ADDRESSES = {
    "t6mp_msstore": (0x25A3280, 0xE4F8E0, 0x3FCD390, 0x3F85390, 0x4211840, 0x3AC400, 0x3AEDA0, 0x3AEE60),
    "t6zm_msstore": (0x25A1300, 0xE4D960, 0x3FCB410, 0x3F83410, 0x420F8C0, 0x3AC740, 0x3AF0E0, 0x3AF1A0,
                     0xE51AA0, 0xE51BF0, 0x3BF8280),
}
# In CustomHook order, ending with Demo_Destructible_WriteGameState and Demo_Destructible_ReadGameState.
HOOKS = {
    "t6mp_msstore": (0xA9960, 0x39AEB0, 0x140420, 0x4A7530, 0x4A83D0, 0x4A85F0, 0x4A88F0, 0x4A92F0,
                     0x4BD7A0, 0x4BD940),
    "t6zm_msstore": (0xA9960, 0x39B150, 0x142D50, 0x4A81C0, 0x4A9060, 0x4A9280, 0x4A9580, 0x4A9F80,
                     0x4BE4A0, 0x4BE640),
}


def main(exe):
    build = pathlib.Path(exe).stem
    defs = ["T6_STORE", "_WIN64"]
    if build == "t6zm_msstore":
        defs.append("T6_STORE_ZM")
    rvas = (C.c_uint * len(ADDRESSES[build]))(*ADDRESSES[build])
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("demo_custom_snapshot_probe.cpp", tmp,
                           ["demo/demo_custom_snapshot_store.cpp", "xanim/xanim_tree_store.cpp"],
                           defines=defs, fakes=("XAnimClearTreeGoalWeightsInternal", "XAnimGetInfoIndex"))
        lib.CustomHook.restype = C.c_void_p
        lib.CustomRun.argtypes = [C.c_void_p, C.POINTER(C.c_uint), *([C.c_uint] * 7), C.c_char_p, C.c_void_p]
        for i, address in enumerate(HOOKS[build]):
            replay.hook(mem, address, lib.CustomHook(i))
        a, b = (C.create_string_buffer(lib.CustomSize()) for _ in range(2))
        rng = random.Random(0x5E3000)
        for op, entry in enumerate(ENTRIES[build]):
            for n in range(2048):
                clients = rng.choice([0, 1, 18, 18, rng.randrange(19)])
                size = rng.choice([0, 1, 2, 3, 4, 5, 384, 384, 384, rng.randrange(192)])
                split = rng.randrange(size + 1)
                start = rng.randrange(8) if size else 0
                data = rng.choice([bytes(384), b"\xff" * 384, rng.randbytes(384)])
                args = (rvas, entry, op, n, clients, size, split, start, data)
                lib.CustomRun(replay.base_of(mem), *args, a)
                lib.CustomRun(None, *args, b)
                if a.raw != b.raw:
                    offset = next(i for i, pair in enumerate(zip(a.raw, b.raw)) if pair[0] != pair[1])
                    raise AssertionError((build, op, n, clients, size, split, start, offset,
                                          a.raw[offset:offset + 20].hex(), b.raw[offset:offset + 20].hex()))
            print(f"{build}: {NAMES[op]} identical on 2048 messages")


if __name__ == "__main__":
    main(sys.argv[1])
