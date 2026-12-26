"""P0074. Compare the entire trace, including untouched fields and face tie-breaking."""
import os
from pathlib import Path
import random
import subprocess
import tempfile
import struct

from harness import SCRATCH

BUILDS = ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"]
PATCH = "P0074"


def check_brush(ctx):
    name = "Store_TraceThroughBrush"
    original, enhanced = ctx.original(name), ctx.enhanced(name)
    rng = random.Random(0x386BA0)
    zero = (0, 0, 0)
    diagonal = [(0.6, 0.8, 0, 1), (0, -0.8, 0.6, 2)]
    cases = [(zero, zero, 1, []), (zero, (14, 0, 0), 1, []),
             ((-20, -20, 0), zero, 1, []), ((12, 12, 12), zero, 0.1, []),
             ((8.125, 0, 0), zero, 1, []), ((9, 0, 0), (8.125, 0, 0), 1, []),
             ((6, 6, 0), zero, 1, diagonal), ((-10, 9, 0), (10, 9, 0), 1, [])]

    def point():
        return tuple(rng.randint(-20, 20) for _ in range(3))

    for _ in range(96):
        cases.append((point(), point(), rng.choice([0.25, 1]), diagonal[:rng.randrange(3)]))
    # Cross vector boundaries, tie the first and last active sides and exercise scalar tails.
    for count in (7, 8, 9, 15, 16, 17):
        for lane in range(count):
            planes = [(1, 0, 0, 100)] * count
            planes[lane] = planes[-1] = diagonal[0]
            cases.append(((7, 7, 0), zero, 1, planes))
            cases.append((zero, (7, 7, 0), 1, planes))
            cases.append(((7, 7, 0), (6, 6, 0), 1, planes))
    for i, (start, end, fraction, planes) in enumerate(cases):
        work = bytearray(200)
        radius, offset = (0, 0) if i < 8 or len(planes) >= 7 else (rng.randrange(4), rng.randrange(4))
        inv = [1 / (a - b) if a != b else 0 for a, b in zip(start, end)]
        for pos, vec in [(112, (radius, radius, radius + offset)), (128, start), (144, end), (160, inv)]:
            struct.pack_into("<3fI", work, pos, *vec, 0x7fc01234)
        struct.pack_into("<ff", work, 192, radius, offset)
        brush = struct.pack("<3fI3fIQ12I", -8, -8, -8, 77, 8, 8, 8, len(planes),
                            SCRATCH if planes else 0, *range(100, 112))

        def setup(w):
            if planes:
                sides = b"".join(struct.pack("<QII", SCRATCH + 16 * (len(planes) + j), 200 + j, 300 + j)
                                 for j in range(len(planes)))
                w.alloc(sides + b"".join(struct.pack("<4f", *plane) for plane in planes))

        result = bytearray(rng.randbytes(64))
        struct.pack_into("<f", result, 16, fraction)
        result[42:45] = bytes([0, 0, 1])
        args = [bytes(work), brush, bytes(result)]
        want = ctx.m.call(original, args, "void", setup)
        got = ctx.m.call(enhanced, args, "void", setup)
        assert want[0] is None and got[0] is None, (i, want[0], got[0])
        assert want[1] == got[1], (i, start, end)


def check_native_groups(ctx):
    cpu = Path("/proc/cpuinfo")
    if ctx.build == "t6zm_msstore" or not cpu.is_file() or "avx2" not in cpu.read_text().split():
        return
    root = Path(__file__).resolve().parents[2]
    flags = [os.environ.get("CXX", "clang++"), "-std=c++17", "-O2", "-ffp-contract=off",
             "-fno-strict-aliasing", "-DT6_STORE", "-I", root]
    with tempfile.TemporaryDirectory() as tmp:
        obj = Path(tmp) / "baseline.o"
        exe = Path(tmp) / "brush"
        subprocess.run([*flags, "-mno-avx", "-DStore_TraceThroughBrush=BaselineTrace", "-c",
                        root / "enhanced/qcommon/cm_trace_simd.cpp", "-o", obj], check=True)
        subprocess.run([*flags, "-mavx2", "-mno-fma", root / "tests/enhanced/renderer_host/brush.cpp",
                        obj, "-o", exe], check=True)
        subprocess.run([exe], check=True)


CHECKS = [check_brush, check_native_groups]
