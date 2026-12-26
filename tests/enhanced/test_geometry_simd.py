"""P0210. Frustum decisions and nearest direction on every Store build."""
import os
from pathlib import Path
import random
import struct
import subprocess
import tempfile

BUILDS = ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"]
PATCH = "P0210"


def check_geometry(ctx):
    rng = random.Random(4614)

    def compare(name, args, ret="int"):
        want = ctx.m.call(ctx.original(name), args, ret)
        got = ctx.m.call(ctx.enhanced(name), args, ret)
        assert want[:2] == got[:2], (name, args)

    for i in range(48):
        planes = struct.pack("<24f", *(rng.uniform(-2, 2) for _ in range(24)))
        lo = struct.pack("<3f", -1, -2, -3)
        hi = struct.pack("<3f", 1, 2, 3)
        count = (0, 1, 5, 6, 6, 8)[i % 6]
        compare("BoxInPlanes", [planes, count, lo, hi])
        compare("SphereInPlanes", [planes, count, lo, ("f", i / 8)])
        direction = struct.pack("<3f", *(rng.uniform(-1, 1) for _ in range(3)))
        compare("DirToByte", [direction], "uchar")
    compare("DirToByte", [0], "uchar")


def check_native_geometry(ctx):
    root = Path(__file__).resolve().parents[2]
    flags = {"t6sp_msstore": ["-DT6_STORE_SP"], "t6zm_msstore": ["-DT6_STORE_ZM"]}.get(ctx.build, [])
    cpu = Path("/proc/cpuinfo")
    if cpu.is_file() and "avx2" in cpu.read_text().split():
        flags.extend(["-mavx2", "-mno-fma"])
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "geometry"
        subprocess.run([os.environ.get("CXX", "clang++"), "-std=c++17", "-O2", "-ffp-contract=off",
                        "-fno-strict-aliasing", "-fms-extensions", "-DT6_STORE", "-DT6_NO_ASSERTS", *flags,
                        "-ffunction-sections", "-Wl,--gc-sections", "-I", root, "-I", root / "include",
                        "-idirafter", root / "tools/recon/include", root / "tests/enhanced/renderer_host/geometry.cpp",
                        "-o", exe], check=True)
        subprocess.run([exe], check=True)


CHECKS = [check_geometry, check_native_geometry]
