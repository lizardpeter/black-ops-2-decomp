"""P0203. Exercise the actual visitor override, including its virtual cache call."""
import os
from pathlib import Path
import subprocess
import tempfile

BUILDS = ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"]
PATCH = "P0203"


def check_sweep_bounds(ctx):
    root = Path(__file__).resolve().parents[2]
    flags = [os.environ.get("CXX", "clang++"), "-std=c++17", "-O2", "-ffp-contract=off",
             "-fno-strict-aliasing", "-fms-extensions", "-DT6_STORE", "-DT6_REPLAY", "-DT6_NO_ASSERTS",
             "-I", root / "include", "-idirafter", root / "tools/recon/include"]
    if ctx.build == "t6sp_msstore":
        flags.append("-DT6_STORE_SP")
    if ctx.build == "t6zm_msstore":
        flags.append("-DT6_STORE_ZM")
    if Path("/proc/cpuinfo").is_file() and "avx2" in Path("/proc/cpuinfo").read_text().split():
        flags.extend(["-mavx2", "-mno-fma"])
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "bounds"
        subprocess.run([*flags, root / "tests/enhanced/sweep_bounds_host.cpp",
                        root / "enhanced/physics/phys_colgeom_visitor_simd.cpp", "-o", exe], check=True)
        subprocess.run([exe], check=True)


CHECKS = [check_sweep_bounds]
