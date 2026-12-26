"""P0211. Quaternion blend checks for all Store modes."""
import os
from pathlib import Path
import struct
import subprocess
import tempfile

BUILDS = ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"]
PATCH = "P0211"


def check_quaternions(ctx):
    for name in ("QuatLerp", "QuatSlerp"):
        original, enhanced = ctx.original(name), ctx.enhanced(name)
        a = struct.pack("<4f", 1, 0, 0, 0)
        # Keep the emulator on the linear Slerp path. Native tests also
        # cover the trig path and all input/output alias combinations.
        for x in (-1.0, -0.975, 0.975, 1.0):
            b = struct.pack("<4f", x, 0.125, -0.25, 0)
            for frac in (-0.5, 0.0, 0.25, 0.5, 1.0, 1.5):
                args = [a, b, ("f", frac), b"X" * 32]
                before = ctx.m.call(original, args, "void")
                after = ctx.m.call(enhanced, args, "void")
                assert before[0] is None and after[0] is None and before[1] == after[1], (name, x, frac)


def check_native_quaternions(ctx):
    root = Path(__file__).resolve().parents[2]
    flags = {"t6sp_msstore": ["-DT6_STORE_SP"], "t6zm_msstore": ["-DT6_STORE_ZM"]}.get(ctx.build, [])
    cpu = Path("/proc/cpuinfo")
    if cpu.is_file() and "avx2" in cpu.read_text().split():
        flags.extend(["-mavx2", "-mno-fma"])
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "quaternion"
        subprocess.run([os.environ.get("CXX", "clang++"), "-std=c++17", "-O2", "-ffp-contract=off",
                        "-fno-strict-aliasing", "-fms-extensions", "-DT6_STORE", "-DT6_NO_ASSERTS", *flags,
                        "-ffunction-sections", "-Wl,--gc-sections", "-I", root, "-I", root / "include",
                        "-idirafter", root / "tools/recon/include", root / "tests/enhanced/renderer_host/quaternion.cpp",
                        "-o", exe], check=True)
        subprocess.run([exe], check=True)


CHECKS = [check_quaternions, check_native_quaternions]
