"""P0064. Compare all sixteen words, including the four that the caller fills after composition."""
import random
import struct

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0064"


def check_skin_matrix(ctx):
    name = "Store_ComposeSkinMatrix"
    original, enhanced = ctx.original(name), ctx.enhanced(name)
    rng = random.Random(0x778D90)

    def matrix(values):
        return b"".join(struct.pack("<3fI", *values[i:i + 3], 0x7fc00001) for i in range(0, 12, 3))

    identity = matrix([1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0])
    shift = matrix([1, 0, 0, 0, 1, 0, 0, 0, 1, -4, 12, -20])
    # The two pairwise sums in the translation are observably different from a left-fold sum.
    cancellation = matrix([1, 0, 0, 0, 1, 0, 0, 0, 1, 2**24, 0, 1])
    axes = matrix([1, 0, 0, 0, 1, 0, 1, 0, 1, -2**24, 3, -1])
    cases = [(identity, shift), (shift, identity), (cancellation, axes)]
    for _ in range(32):
        cases.append(tuple(matrix([rng.uniform(-8192, 8192) for _ in range(12)]) for _ in range(2)))
    for i, (left, right) in enumerate(cases):
        args = [left, right, rng.randbytes(80)]
        want = ctx.m.call(original, args, "void")
        got = ctx.m.call(enhanced, args, "void")
        assert want[0] is None and got[0] is None, (i, want[0], got[0])
        assert got[1] == want[1], i
        for offset in (12, 28, 44, 60):
            assert got[1][2][offset:offset + 4] == args[2][offset:offset + 4], i


CHECKS = [check_skin_matrix]
