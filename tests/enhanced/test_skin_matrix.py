"""P0072. Compare all sixteen words, including the four that the caller fills after composition."""
import os
from pathlib import Path
import random
import subprocess
import tempfile
import struct

BUILDS = ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"]
PATCH = "P0072"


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



def check_pose_conversions(ctx):
    rng = random.Random(1470)
    cases = [(0, 0, 0, 1, -0.0, 0, 0, 2), (0, 1, 0, 0, 2, -4, 8, 2),
             (0.5, 0.5, -0.5, -0.5, 17, -18, 54, 2), (1, -1, 2, 0, 20, -30, 40, 0)]
    for _ in range(30):
        cases.append([rng.uniform(-1, 1) for _ in range(4)] +
                     [rng.uniform(-10000, 10000) for _ in range(3)] + [rng.uniform(0, 4)])
    for name in ("Store_QuatToSkinMatrix", "Store_QuatToInverseSkinMatrix"):
        for i, pose in enumerate(cases):
            args = [struct.pack("<8f", *pose), rng.randbytes(80)]
            want = ctx.m.call(ctx.original(name), args, "void")
            got = ctx.m.call(ctx.enhanced(name), args, "void")
            assert want[0] is None and got[0] is None, (name, i, want[0], got[0])
            assert got[1] == want[1], (name, i)


def check_native_skin(ctx):
    if ctx.build != BUILDS[0]:
        return
    root = Path(__file__).resolve().parents[2]
    flags = [os.environ.get("CXX", "clang++"), "-std=c++17", "-DT6_STORE", "-O2", "-ffp-contract=off",
             "-fno-strict-aliasing", "-I", root, "-I", root / "include"]
    with tempfile.TemporaryDirectory() as tmp:
        obj, exe = Path(tmp) / "skin.o", Path(tmp) / "skin"
        subprocess.run([*flags, "-mavx2", "-mno-fma", "-c", root / "enhanced/gfx_d3d/r_model_skin_simd.cpp",
                        "-o", obj], check=True)
        subprocess.run([*flags, root / "tests/enhanced/renderer_host/skin.cpp", obj, "-o", exe], check=True)
        result = subprocess.run([exe])
        if result.returncode == 77:
            print("Skipping native bone checks on a host without AVX2")
        else:
            result.check_returncode()


CHECKS = [check_skin_matrix, check_pose_conversions, check_native_skin]
