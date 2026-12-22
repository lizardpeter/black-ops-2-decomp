"""Calls between the exe and the DLL, where the exe's link-time code generation relies on more than the convention.

B0178: a replacement leaves alone the registers its callers in the exe keep values in (tools/kept_registers.py).

Runs what the loader points the exe at, the redirect table's entries, with a known value in each such register.

B0180: a narrow argument reaches the exe widened to 32 bits, whatever was in the rest of the register.
"""
import struct
import sys
from pathlib import Path

import pefile
from unicorn import x86_const as x86

from harness import OBJECTS

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import build_recon  # noqa: E402
import kept_registers  # noqa: E402

PATCH = "B0178"
BUILDS = ["t6mp_msstore", "t6zm_msstore"]
CULL = {"t6mp_msstore": 0x140756090, "t6zm_msstore": 0x140753BD0}
SKIN = {"t6mp_msstore": (0x140241470, 0x1402415D0), "t6zm_msstore": (0x14023FC40, 0x14023FDA0)}


def redirects(ctx):
    image = ctx.recon
    read = lambda va, n: bytes(ctx.m.mu.mem_read(va, n))
    table = image.exports["t6_redirects"]
    count, = struct.unpack("<Q", read(table, 8))
    rows = (struct.unpack("<QQ", read(table + 8 + 32 * i, 16)) for i in range(count))
    return {0x140000000 + rva: target for rva, target in rows}


def kept(ctx, targets):
    exe = pefile.PE(data=ctx.m.images[0].pe.__data__, fast_load=True)
    return kept_registers.kept(exe, kept_registers.pdata(exe), targets)


def check_the_known_cases_are_found(ctx):
    found = {va: set(r) for va, r in kept(ctx, set(redirects(ctx))).items()}
    assert found[CULL[ctx.build]] == {"rcx", "r11"}, found
    assert set(found) == {CULL[ctx.build], *SKIN[ctx.build]}, {hex(va): r for va, r in found.items()}


def check_registers_survive(ctx):
    table = redirects(ctx)
    floats = lambda *v: struct.pack(f"<{len(v)}f", *v)
    clip = floats(1, -1, 1, 1, 0) * 7 + bytes(320 - 140) + struct.pack("<I", 7) + bytes(16)  # both of its loops
    skin = floats(0.5, 0.5, 0.5, 0.5, 1, 2, 3, 2)
    for va, registers in kept(ctx, set(table)).items():
        arguments = [floats(-2, -3, -4), floats(5, 6, 7), clip] if va == CULL[ctx.build] else [skin, OBJECTS]
        ids = {r: getattr(x86, f"UC_X86_REG_{r.upper()}") for r in registers}
        before = {}

        def enter(mu):
            for i, (r, register) in enumerate(ids.items()):
                if r not in ("rcx", "rdx", "r8")[:len(arguments)]:
                    mu.reg_write(register, 0x1122334455660000 + i)
                before[r] = mu.reg_read(register)

        ret, *_ = ctx.m.call(table[va], arguments, "int", at={table[va]: enter})
        assert not isinstance(ret, str), ret
        after = {r: ctx.m.mu.reg_read(register) for r, register in ids.items()}
        assert before and after == before, (hex(va), before, after)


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


CHECKS = [check_the_known_cases_are_found, check_registers_survive, check_narrow_arguments_are_widened]
