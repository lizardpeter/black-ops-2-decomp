"""B0180: a bool, char or short argument reaches the exe widened to 32 bits, whatever was in the rest of the register.

The exe's functions use the whole register, since link-time code generation knows all of their callers widen it. The
DLL's thunks into the exe do the same (tools/build_recon.py, widen).
"""
import sys
from pathlib import Path

from unicorn import x86_const as x86

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import build_recon  # noqa: E402

PATCH = "B0180"
BUILDS = ["t6mp_msstore", "t6zm_msstore"]


def check_narrow_arguments_are_widened(ctx):
    widen = build_recon.widen
    assert widen("void __cdecl f(int, unsigned short, char, bool, char)") == \
        ["\tmovzwl %dx, %edx", "\tmovsbl %r8b, %r8d", "\tmovzbl %r9b, %r9d"]
    assert widen("public: bool __cdecl C::f(char const *, bool)") == ["\tmovzbl %r8b, %r8d"]
    assert widen("public: static void __cdecl C::f(bool)") == ["\tmovzbl %cl, %ecx"]
    assert widen("void __cdecl f(void (__cdecl *)(int, bool), float const (*)[3], bool)") == ["\tmovzbl %r8b, %r8d"]
    assert widen("union XAssetHeader __cdecl f(int, bool)") == []  # which register is which isn't known
    # and in the DLL: what Scr_FreeThread is given for a handle with a dirty upper half
    name = "?Scr_FreeThread@@YAXW4scriptInstance_t@@G@Z"
    lines = (ROOT / "build" / ctx.build / "enhanced" / "recon.map").read_text().splitlines()
    thunk = next(int(line.split()[2], 16) for line in lines if line.split()[1:2] == [name])
    seen = []
    ctx.m.call(thunk - 0x180000000 + ctx.recon.base, [1, 0xFFFF0A6D], "void",
               fakes=ctx.hooks({"Scr_FreeThread": lambda mu: seen.append(mu.reg_read(x86.UC_X86_REG_EDX))}))
    assert seen == [0x0A6D], [hex(v) for v in seen]


CHECKS = [check_narrow_arguments_are_widened]
