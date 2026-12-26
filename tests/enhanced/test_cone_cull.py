"""Run the same cone cases as the stock replay against the enhanced functions."""
import ctypes as C
import os
from pathlib import Path
import subprocess
import sys
import tempfile

BUILDS = ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"]
PATCH = "P0202"


def check_cone_cull(ctx):
    root = Path(__file__).resolve().parents[2]
    sys.path.insert(0, str(root / "tests/replay"))
    try:
        import replay
    finally:
        sys.path.pop(0)
    from harness import original_exe
    import symbols

    spec = symbols.build_spec(ctx.build)
    rvas = (C.c_uint * 3)(*(ctx.original(name) - spec["image_base"] for name in
                             ("CullBoxFromCone", "CullBoxFromConicSectionOfSphere", "CullSphereFromCone")))
    with tempfile.TemporaryDirectory() as tmp, replay.map_image(original_exe(ctx.build), spec["exe"]["sha256"]) as mem:
        out = Path(tmp) / "cones.so"
        cmd = [os.environ.get("CXX", "clang++"), "-std=c++17", "-O2", "-ffp-contract=off", "-fno-math-errno",
               "-fPIC", "-shared", "-fms-extensions", "-DT6_STORE", "-DT6_REPLAY", "-DT6_NO_ASSERTS",
               "-I", root / "include", "-idirafter", root / "tools/recon/include",
               root / "tests/replay/cone_cull_probe.cpp", root / "enhanced/universal/com_cull_simd.cpp", "-o", out]
        if Path("/proc/cpuinfo").is_file() and "avx2" in Path("/proc/cpuinfo").read_text().split():
            cmd.extend(["-mavx2", "-mno-fma"])
        subprocess.run(cmd, check=True)
        lib = C.CDLL(str(out))
        lib.CompareCull.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint]
        for seed in range(65536):
            failed = lib.CompareCull(mem.addr, rvas, seed)
            assert not failed, (ctx.build, seed, failed)


CHECKS = [check_cone_cull]
