"""P0070, P0073: a replaced function leaves alone the registers its callers in the exe rely on (Store MP and ZM).

The exe's link-time code generation keeps values in volatile registers across a call when the callee doesn't touch
them. R_CullBoxLeaf and the two pose conversions have such callers (tools/recon/call_registers.py finds them; the build
stops at any other). Each is entered here where the loader sends the exe's calls, from a caller that fills every
volatile register: the ones the original leaves alone come back as they were, with the original's result.
"""
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools" / "recon"))
from harness import OBJECTS, original_exe  # noqa: E402

PATCH = "P0070"
BUILDS = ["t6mp_msstore", "t6zm_msstore", "t6sp_msstore"]
NAMES = {"R_CullBoxLeaf": {"r11", "rcx"}, "Store_QuatToSkinMatrix": {"r8", "r9", "r10", "r11"},
         "Store_QuatToInverseSkinMatrix": {"rcx", "r8", "r9", "r10"}}
CODE, OUT, ARGS = OBJECTS + 0x1000, OBJECTS + 0x2000, OBJECTS + 0x3000
FILLED = {"r8": 0x1111111188888888, "r9": 0x2222222299999999, "r10": 0x33333333AAAAAAAA, "r11": 0x44444444BBBBBBBB}
MOV_IMM = {"rcx": b"\x48\xb9", "rdx": b"\x48\xba", "r8": b"\x49\xb8", "r9": b"\x49\xb9", "r10": b"\x49\xba",
           "r11": b"\x49\xbb", "rax": b"\x48\xb8"}
STORE = {"rcx": b"\x48\x89\x8b", "r8": b"\x4c\x89\x83", "r9": b"\x4c\x89\x8b", "r10": b"\x4c\x89\x93",
         "r11": b"\x4c\x89\x9b"}  # mov [rbx + disp32], reg


def caller(target, regs):
    """push rbx; sub rsp, 32; fill the registers; call target; store them at OUT; rax = the result; ret"""
    code = b"\x53\x48\x83\xec\x20\x48\xbb" + struct.pack("<Q", OUT)
    for reg, value in regs.items():
        code += MOV_IMM[reg] + struct.pack("<Q", value)
    code += MOV_IMM["rax"] + struct.pack("<Q", target) + b"\xff\xd0"
    for i, reg in enumerate(STORE):
        code += STORE[reg] + struct.pack("<i", 8 * i)
    return code + b"\x48\x83\xc4\x20\x5b\xc3"


def entry(ctx, va):
    """Where the loader sends the exe's calls of va."""
    table = ctx.recon.exports["t6_redirects"]
    base = ctx.m.images[0].base
    count = struct.unpack("<Q", bytes(ctx.m.mu.mem_read(table, 8)))[0]
    for i in range(count):
        rva, target = struct.unpack("<QQ", bytes(ctx.m.mu.mem_read(table + 8 + 32 * i, 16)))
        if base + rva == va:
            return target
    raise AssertionError(f"{va:X} is not replaced")


def check_registers(ctx):
    import pefile
    import call_registers
    image = call_registers.Image(pefile.PE(str(original_exe(ctx.build)), fast_load=True))
    for name, expected in NAMES.items():
        va = ctx.original(name)
        assert set(call_registers.kept(image, va)) == expected, name
        regs = dict(FILLED, rcx=ARGS, rdx=ARGS + 0x100)
        if name == "R_CullBoxLeaf":
            regs = dict(regs, rdx=ARGS + 0xC, r8=ARGS + 0x200)
        ran = {}
        for which, target in (("original", va), ("enhanced", entry(ctx, va))):
            code = CODE + 0x100 * len(ran) + 0x200 * list(NAMES).index(name)  # its own place: translated code is kept

            def setup(w):
                w.write(code, caller(target, regs))
                w.write(ARGS, struct.pack("<8f", 0.5, 0.5, 0.5, 0.5, 1.0, 2.0, 3.0, 0.0))
                w.write(ARGS + 0x200, struct.pack("<64f", *[0.25 * i - 3 for i in range(64)]))
            got = ctx.m.call(code, [], "int", setup, {}, {})
            assert not isinstance(got[0], str), (name, which, got[0])
            after = {reg: struct.unpack("<Q", b"".join(got[2].get(OUT + 8 * i + k, b"\0") for k in range(8)))[0]
                     for i, reg in enumerate(STORE)}
            ran[which] = after, {a: v for a, v in got[2].items() if ARGS <= a < ARGS + 0x1000}, got[0]
            for reg in expected:
                assert after[reg] == regs[reg], (name, which, reg, hex(after[reg]))
        assert ran["enhanced"][1] == ran["original"][1], name
        if name == "R_CullBoxLeaf":
            assert ran["enhanced"][2] == ran["original"][2]


CHECKS = [check_registers]
