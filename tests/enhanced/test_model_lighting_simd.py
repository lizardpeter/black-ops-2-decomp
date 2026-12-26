"""P0069. The native variants and the enhanced DLL against the three Store executables."""
import os
from pathlib import Path
import random
import struct
import subprocess
import tempfile

BUILDS = ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"]
PATCH = "P0069"


def check_native_lighting(ctx):
    if ctx.build != BUILDS[0]:
        return
    root = Path(__file__).resolve().parents[2]
    host = root / "tests/enhanced/renderer_host"
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "lighting"
        variants = [[], ["-DT6_D3D12"]]
        cpu = Path("/proc/cpuinfo")
        if cpu.is_file() and "avx2" in cpu.read_text().split():
            variants += [["-mavx2", "-mno-fma", *flags] for flags in variants]
        for flags in variants:
            subprocess.run([os.environ.get("CXX", "clang++"), "-std=c++17", "-O2", "-ffp-contract=off",
                            "-fno-strict-aliasing", "-DT6_STORE", *flags, "-I", root, "-I", root / "include",
                            "-I", root / "enhanced/include", "-I", host, host / "lighting.cpp", "-o", exe], check=True)
            subprocess.run([exe], check=True)


def check_lighting_exe(ctx):
    import symbols

    def compare(name, args, setup=None):
        want = ctx.m.call(ctx.original(name), args, "void", setup)
        got = ctx.m.call(ctx.enhanced(name), args, "void", setup)
        assert want[0] is None and got[0] is None, (name, want[0], got[0])
        assert want[1] == got[1], name

    rng = random.Random(131)
    for values in ([-20, -16, -15.9, -1, 0, 0.01, 2, 4, 8, 15.9, 16, 17],
                   [rng.uniform(-24, 24) for _ in range(12)]):
        compare("R_EncodeLightingSH", [struct.pack("<12f", *values), b"X" * 40])
    pitch = symbols.resolve(ctx.build, "?s_modelLightingRowPitch@@3IA")[0]
    depth = symbols.resolve(ctx.build, "?s_modelLightingDepthDelta@@3IA")[0]
    for row, extra in ((16, 0), (64, 32), (2048, 128)):
        def setup(w):
            w.u32(pitch, row)
            w.u32(depth, row + extra)

        data = [rng.uniform(0, 40) for _ in range(56 * 4)]
        data[:4] = [0, 32, 64, -1]
        compare("R_ConvertModelLightingSample",
                [struct.pack("<224f", *data), b"X" * (4 * (4 * row + extra))], setup)


CHECKS = [check_native_lighting, check_lighting_exe]
