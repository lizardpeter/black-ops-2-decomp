"""Snapshot serialization in isolation and as part of generation, embedding and keyframe indexing."""
import ctypes as C
import pathlib
import sys

import replay

# Entry, demo, demo_defaultSnapInfo, demo_defaultPlayerState, demo_client, clients, cl_maxLocalClients,
# cls, svs, svsHeader, clGlasses, cg_entitiesArray, clientObjMap, Dvar_GetInt, MSG_GetNetFieldList,
# MSG_WriteDeltaStruct, MSG_WriteDeltaPlayerstate, MSG_WriteEntity and MSG_WriteEntityIndex,
# MSG_WriteExpGolomb0, MSG_WriteBigString, CCS_FindConfigStringRow, MSG_Embed, clientConnections,
# msgInit, Demo_GenerateKeyFrameSnapshot and Demo_WriteKeyFrameInformation.
ADDRESSES = {
    "t6mp_msstore": (0x5E33B0, 0x25A3280, 0x2656748, 0x2653B30, 0x25A3240, 0xE61BF8, 0xE5CA9C,
                     0x2CB7C80, 0x2FFD580, 0x2121180, 0x25A31B0, 0xE4F8E0, 0x3FCD390, 0x46B950,
                     0x3B8B80, 0x3C1450, 0x3BDED0, 0x3C2220, 0x3B9450, 0x3AC860, 0x3ACFE0, 0x43B430,
                     0x3AC5A0, 0xE5CB18, 0x3FCE19C, 0x5E4830, 0x5E4960),
    "t6zm_msstore": (0x5E32C0, 0x25A1300, 0x26547C8, 0x2651BB0, 0x25A12C0, 0xE5FC78, 0xE5AB1C,
                     0x2CB5D00, 0x2FFB600, 0x211F200, 0x25A1230, 0xE4D960, 0x3FCB410, 0x46C640,
                     0x3B8EC0, 0x3C1790, 0x3BE210, 0x3C2560, 0x3B9790, 0x3ACBA0, 0x3AD320, 0x43C7E0,
                     0x3AC8E0, 0xE5AB98, 0x3FCC21C, 0x5E4740, 0x5E4870),
}
# __chkstk, memcpy, memset, memcmp, BigLong, LongNoSwap, ShortNoSwap.
IMPORTS = {
    "t6mp_msstore": (0x8706C0, 0x8A7A60, 0x8A79E0, 0x8A7A30, 0x41C4FA0, 0x471A80, 0x471A70),
    "t6zm_msstore": (0x86E1B0, 0x8A5A60, 0x8A59E0, 0x8A5A30, 0x41C3020, 0x472770, 0x472760),
}
# Com_IsDedicatedServer, SV_SetServerStaticHeader, GlassCl_WriteDemoSnapshot, destructibles, Dvar_Sort and clip commands.
HOOKS = {
    "t6mp_msstore": (0xA9960, 0x3DC500, 0x5BADF0, 0x4BD7A0, 0x46A360, 0x5E5C40),
    "t6zm_msstore": (0xA9960, 0x3DC680, 0x5B9C00, 0x4BE4A0, 0x46B050, 0x5E5B50),
}
FUNCTIONS = [(build, f"{0x140000000 + rvas[0]:X}", "Demo_GenerateUncompressedSnapshot")
             for build, rvas in ADDRESSES.items()]


def main(exe):
    build = pathlib.Path(exe).stem
    addresses = (C.c_uint * len(ADDRESSES[build]))(*ADDRESSES[build])
    defs = ["T6_STORE", "_WIN64", "_atoi64=atoll", "_vsnprintf=vsnprintf"]
    if build == "t6zm_msstore":
        defs.append("T6_STORE_ZM")
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        sources = ["demo/demo_uncompressed_store.cpp", "demo/demo_custom_snapshot_store.cpp",
                   "demo/demo_configstrings_store.cpp", "universal/q_shared.cpp", "demo/demo_common.cpp",
                   "demo/demo_keyframe_store.cpp", "demo/demo_keyframe_index_store.cpp"]
        lib = replay.build("demo_uncompressed_probe.cpp", tmp, sources, defines=defs)
        lib.UncompressedRun.argtypes = [C.c_void_p, C.c_void_p, C.c_bool, *([C.c_int] * 4), C.c_void_p]
        stack, copy, fill, compare, big_long, long_no_swap, short_no_swap = IMPORTS[build]
        mem[stack] = 0xC3  # __chkstk reads the Windows TEB.
        for slot, fn in zip((copy, fill, compare), (lib.SnapshotCopy, lib.SnapshotSet, lib.SnapshotCompare)):
            replay.set_pointer(mem, slot, C.cast(fn, C.c_void_p).value)
        replay.set_pointer(mem, big_long, mem.addr + long_no_swap)
        replay.set_pointer(mem, big_long + 8, mem.addr + short_no_swap)
        hooks = (lib.SnapshotDedicated, lib.SnapshotHeader, lib.SnapshotGlass, lib.SnapshotDestructible,
                 lib.SnapshotSort, lib.SnapshotClip)
        for address, fn in zip(HOOKS[build], hooks):
            replay.hook(mem, address, C.cast(fn, C.c_void_p).value)
        a, b = (C.create_string_buffer(lib.UncompressedSize()) for _ in range(2))
        n = 0
        for flags in range(256):
            # -1 runs the whole keyframe path, whose message capacity comes from demo.
            for capacity in (65536, 0, 3, 21, 64, 256, 1024, -1):
                n += 1
                args = (flags, n, capacity, n % 8 if capacity else 0)
                lib.UncompressedRun(mem.addr, addresses, True, *args, a)
                lib.UncompressedRun(mem.addr, addresses, False, *args, b)
                if a.raw != b.raw:
                    offset = next(i for i, pair in enumerate(zip(a.raw, b.raw)) if pair[0] != pair[1])
                    raise AssertionError((args, offset, a.raw[offset:offset + 24].hex(), b.raw[offset:offset + 24].hex()))
        print(f"{build}: {n} snapshot outputs and server state identical, including 256 keyframe writes")


if __name__ == "__main__":
    main(sys.argv[1])
