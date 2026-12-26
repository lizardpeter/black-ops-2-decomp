"""P0205. Compare both renderer sorts with the selected Store executable."""
import os
from pathlib import Path
import random
import struct
import subprocess
import tempfile

BUILDS = ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"]
PATCH = "P0205"


def check_store_sort(ctx):
    rng = random.Random(0x739BA0)

    def compare(name, args):
        expected = ctx.m.call(ctx.original(name), args, "void")
        actual = ctx.m.call(ctx.enhanced(name), args, "void")
        assert expected[0] is None and actual[0] is None and expected[1] == actual[1], (name, args[-1])

    for n in (0, 1, 2, 4, 7, 8, 9, 11, 12, 14, 15, 16, 17, 32, 63):
        for modulus in (5, 1 << 64):
            keys = [rng.randrange(modulus) for _ in range(n)]
            compare("R_SortDrawSurfs", [struct.pack(f"<{n}Q", *keys) + b"!" * 16, n])
        for values in ([rng.randrange(5) for _ in range(n)], list(range(n)), [rng.random() for _ in range(n)]):
            compare("R_StaticModelCameraDistSort", [struct.pack(f"<{n}H", *range(n)) + b"!" * 16,
                                                    struct.pack(f"<{n}f", *values) + b"?" * 16, n])


def check_native_sort(ctx):
    if ctx.build == BUILDS[1]:
        return
    root = Path(__file__).resolve().parents[2]
    cpu = Path("/proc/cpuinfo")
    flags = ["-mavx2", "-mno-fma"] if cpu.is_file() and "avx2" in cpu.read_text().split() else []
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "sort"
        subprocess.run([os.environ.get("CXX", "clang++"), "-std=c++17", "-O2", "-ffp-contract=off",
                        "-DT6_STORE", *flags, root / "tests/enhanced/renderer_host/sort.cpp",
                        root / "enhanced/gfx_d3d/r_drawsurf_simd.cpp",
                        root / "enhanced/gfx_d3d/r_add_staticmodel_simd.cpp", "-o", exe], check=True)
        subprocess.run([exe], check=True)


CHECKS = [check_store_sort, check_native_sort]
