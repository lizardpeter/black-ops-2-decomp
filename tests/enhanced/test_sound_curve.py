"""P0209. Compare distance attenuation against each Store binary and the scalar reconstruction."""
import os
from pathlib import Path
import struct
import subprocess
import tempfile

BUILDS = ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"]
PATCH = "P0209"


def check_curve(ctx):
    name = "Snd_DistanceCurveEval"
    original, enhanced = ctx.original(name), ctx.enhanced("Enhanced_TestDistanceCurve")
    for xs in ([i / 8 for i in range(8)], [0, 0.25, 0.25, 0.5, 0.625, 0.75, 0.875, 1]):
        curve = struct.pack("<36x16f", *(v for i, x in enumerate(xs) for v in (x, (7 - i) / 8)))
        for low, high in ((0, 8), (8, 0), (3, 3)):
            for step in range(-1, 19):
                args = [curve, ("f", step * 0.5), ("f", low), ("f", high)]
                want = ctx.m.call(original, args, "float")
                got = ctx.m.call(enhanced, args, "float")
                assert struct.pack("<f", want[0]) == struct.pack("<f", got[0]), (xs, step, low, high)
                assert want[1] == got[1]


def check_native_curve(ctx):
    root = Path(__file__).resolve().parents[2]
    cpu = Path("/proc/cpuinfo")
    flags = {"t6sp_msstore": ["-DT6_STORE_SP"], "t6zm_msstore": ["-DT6_STORE_ZM"]}.get(ctx.build, [])
    if cpu.is_file() and "avx2" in cpu.read_text().split():
        flags.extend(["-mavx2", "-mno-fma"])
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "curve"
        subprocess.run([os.environ.get("CXX", "clang++"), "-std=c++17", "-O2", "-ffp-contract=off",
                        "-fno-strict-aliasing", "-fms-extensions", "-DT6_STORE", *flags,
                        "-I", root, "-I", root / "include", "-idirafter", root / "tools/recon/include",
                        root / "tests/enhanced/sound_curve_host.cpp", "-o", exe], check=True)
        subprocess.run([exe], check=True)


CHECKS = [check_curve, check_native_curve]
