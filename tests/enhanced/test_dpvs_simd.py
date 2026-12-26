"""P0070. Compare the leaf's result and untouched inputs against the original Store code."""
import random
import struct

BUILDS = ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"]
PATCH = "P0070"


def check_cull_box_leaf(ctx):
    rng = random.Random(756090)
    original, enhanced = ctx.original("R_CullBoxLeaf"), ctx.enhanced("R_CullBoxLeaf")
    lo = struct.pack("<3f", -2, -3, -4)
    hi = struct.pack("<3f", 5, 6, 7)

    def compare(planes):
        clip = bytearray(b"X" * 324)
        struct.pack_into("<I", clip, 320, len(planes))
        for index, plane in enumerate(planes):
            struct.pack_into("<4f", clip, index * 20, *plane)
        args = [lo, hi, bytes(clip)]
        want = ctx.m.call(original, args)
        got = ctx.m.call(enhanced, args)
        assert want[0] in (0, 1) and got[:2] == want[:2], (planes, want[0], got[0])

    for count in range(17):
        visible = [(1, -1, 1, 1)] * count
        compare(visible)
        compare([[rng.uniform(-10, 10) for _ in range(4)] for _ in range(count)])
        if count:
            for index in range(count):
                planes = visible.copy()
                planes[index] = (-1, 0, 0, -2)  # exactly touching the plane rejects
                compare(planes)
    for offset in (0.0, -0.0, -4.9999995, -5.0000005, float("nan")):
        for count in (4, 8, 12, 16):
            compare([(1, 0, 0, offset)] * count)


CHECKS = [check_cull_box_leaf]
