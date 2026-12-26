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


def check_runtime_registers(ctx):
    """Execute the generated Win64 call body with a callee that uses all its shadow space and scratch registers."""
    import runpy
    import struct
    import unicorn as uc
    from unicorn import x86_const as x

    runtime = runpy.run_path(str(Path(__file__).resolve().parents[2] / "tools/runtime_link.py"))
    gprs = ["rcx", "rdx", "r8", "r9", "r10", "r11"]
    vectors = [f"xmm{i}" for i in range(1, 6)]
    counts = {"CullBoxFromCone": 1, "CullBoxFromConicSectionOfSphere": 2, "CullSphereFromCone": 1}
    for sym, slots in runtime["_SIMD_STACK_SLOTS"].items():
        assert slots == counts.get(sym[1:].split("@")[0], 0)
        regs = gprs + vectors
        body = runtime["_save_call"](sym, regs)
        # Use a local label so the host assembler resolves the call without a link step.
        lines = [line.replace(f'"{sym}"', ".Ltarget") for line in body if ".seh_" not in line]
        lines += [".Ltarget:", "retq"]
        with tempfile.TemporaryDirectory() as tmp:
            obj, binary = Path(tmp) / "call.o", Path(tmp) / "call.bin"
            subprocess.run(["as", "--64", "-o", obj, "-"], input="\n".join(lines) + "\n", text=True, check=True)
            subprocess.run(["objcopy", "-O", "binary", "-j", ".text", obj, binary], check=True)
            code = binary.read_bytes()
        mu = uc.Uc(uc.UC_ARCH_X86, uc.UC_MODE_64)
        base, sp, end = 0x10000, 0x12808, 0x11000
        mu.mem_map(base, 0x3000)
        mu.mem_write(base, code)
        args = struct.pack("<QQ", 0x123456789ABCDEF0, 0xFEDCBA9876543210)[:slots * 8]
        mu.mem_write(sp, struct.pack("<Q", end) + bytes(32) + args)
        mu.reg_write(x.UC_X86_REG_RSP, sp)
        initial = {getattr(x, "UC_X86_REG_" + reg.upper()): (i + 1) * (2**96 + 1 if reg in vectors else 2**48 + 1)
                   for i, reg in enumerate(regs)}
        for reg, value in initial.items():
            mu.reg_write(reg, value)
        target = base + len(code) - 1
        mu.emu_start(base, target, count=100)
        assert mu.reg_read(x.UC_X86_REG_RIP) == target
        frame = mu.reg_read(x.UC_X86_REG_RSP)
        assert frame % 16 == 8 and (not slots or mu.mem_read(frame + 40, len(args)) == args)
        mu.mem_write(frame + 8, b"\xAA" * (32 + len(args)))
        for reg, value in initial.items():
            assert mu.reg_read(reg) == value
            mu.reg_write(reg, 0)
        mu.reg_write(x.UC_X86_REG_RAX, 12345)
        mu.emu_start(target, end, count=100)
        assert mu.reg_read(x.UC_X86_REG_RIP) == end and mu.reg_read(x.UC_X86_REG_RSP) == sp + 8
        assert mu.reg_read(x.UC_X86_REG_RAX) == 12345
        assert all(mu.reg_read(reg) == value for reg, value in initial.items())


CHECKS = [check_cone_cull, check_runtime_registers]
