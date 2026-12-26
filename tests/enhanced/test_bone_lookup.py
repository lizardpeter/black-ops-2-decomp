"""P0198. Compare model filtering, cached hits and SIMD misses with the stock C++."""
import os
from pathlib import Path
import subprocess
import tempfile

BUILDS = ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"]
PATCH = "P0198"


def check_bone_lookup(ctx):
    root = Path(__file__).resolve().parents[2]
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "bones"
        flags = {"t6sp_msstore": ["-DT6_STORE_SP"], "t6zm_msstore": ["-DT6_STORE_ZM"]}.get(ctx.build, [])
        cpu = Path("/proc/cpuinfo")
        if cpu.is_file() and "avx2" in cpu.read_text().split():
            flags.extend(["-mavx2", "-mno-fma"])
        subprocess.run([os.environ.get("CXX", "clang++"), "-std=c++17", "-O2", "-ffp-contract=off",
                        "-fno-strict-aliasing", "-DT6_STORE", *flags, "-I", root, "-I", root / "include",
                        "-I", root / "tools/recon/include", root / "tests/enhanced/renderer_host/bones.cpp",
                        "-o", exe], check=True)
        subprocess.run([exe], check=True)


CHECKS = [check_bone_lookup]
