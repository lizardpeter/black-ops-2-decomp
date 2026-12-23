"""P0163: Zombies' AI in 10 ms steps between game frames while sv_snapshotRate is above 20 (Store ZM; enhanced/server_mp/ai_steps.cpp).

- Installing it changes one instruction of the exe, SV_ServerThread's call of G_RunFrame, and nothing at 20. In MP,
  whose code differs, it changes nothing at all.
- Above 20, each instruction in the list reads the number it should: decoded again from the exe, it is the same
  instruction with the same registers, and its number is the 50 ms one's step: a fifth, or the fifth root of a factor.
  Back at 20 every byte of the exe is the original's.
- "A new half second" is found once every 500 ms, at the same times, by the original's 50 ms thinks and by 10 ms ones.
- The steps run at frame + 10, 20, 30 and 40 ms, each once however the network loop's calls fall; the frame first runs
  those it has missed; they run for actors only; and the clocks they set are put back.
"""
import math
import random
import struct

import capstone
import unicorn
from unicorn import x86_const as x86

import symbols
from harness import OBJECTS

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0163"
NEARBY = 0x145000000           # where the module looks first
PROTECT = NEARBY + 0x8000      # a VirtualProtect for GetProcAddress to give: the exe imports none
EXE = 0x140000000
RATE = 0x7E57
FRAME_CALL = 0x1403D8915
ANIM_INIT_CALL, ANIM_INIT = 0x14029EEDE, 0x1404A7720
ANIM_LOAD = 0x14030959E
HALF_SECOND, HALF_SECOND_END = 0x14052CD41, 0x14052CD70
CS = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
CS.detail = True

# address: what a 10 ms step's number is, from the 50 ms number the original reads
FIFTH, SQUARE, TIMES5, ROOT = "fifth", "square", "times 5", "root"
NUMBERS = {
    0x1405283AF: FIFTH, 0x1405283B8: SQUARE, 0x14052CD7A: FIFTH, 0x14052CDA3: FIFTH, 0x14052CDCF: FIFTH,
    0x14052CDEF: FIFTH, 0x14052D90C: "blend", 0x14052D92A: ROOT, 0x14052E813: TIMES5, 0x14053707D: FIFTH,
    0x140537094: ROOT, 0x1405370D3: FIFTH, 0x1405370ED: "brake", 0x14053E657: FIFTH, 0x14053EA6D: FIFTH,
    0x14053EA9B: FIFTH, 0x14054BCAE: TIMES5,
}
WANT = {FIFTH: lambda x: x / 5, SQUARE: lambda x: x / 25, TIMES5: lambda x: x * 5, ROOT: lambda x: x ** 0.2,
        "blend": lambda x: 1 - (1 - x) ** 0.2,   # five blends leave what one did
        "brake": lambda x: (1 + x) ** 0.2 - 1}   # speed += speed * x, five times
WAITS = [0x140522773, 0x140525E84, 0x140525F8A]  # add eax, 50
FRAME_MSEC = 0x1405229E4                         # mov dword ptr [actor's frame], 50


def arg(mu, i):
    return mu.reg_read((x86.UC_X86_REG_RCX, x86.UC_X86_REG_RDX, x86.UC_X86_REG_R8, x86.UC_X86_REG_R9)[i])


def setup_imports(ctx):
    mu = ctx.m.mu
    if not any(lo <= NEARBY <= hi for lo, hi, _ in mu.mem_regions()):
        mu.mem_map(NEARBY, 0x10000)
        mu.mem_write(PROTECT, b"\xB8\x01\x00\x00\x00\xC3")  # mov eax, 1; ret
    mu.mem_write(NEARBY, b"\0" * 0x1000)
    ax = x86.UC_X86_REG_RAX
    def compare(m, mu):
        a, b = (bytes(mu.mem_read(arg(mu, i), arg(mu, 2))) for i in (0, 1))
        mu.reg_write(ax, (a > b) - (a < b) & 0xFFFFFFFF)
    ctx.imports({"vcruntime140.dll!memcmp": (compare, 3),
                 "kernel32.dll!GetModuleHandleW": (lambda m, mu: mu.reg_write(ax, EXE), 1),
                 "kernel32.dll!GetProcAddress": (lambda m, mu: mu.reg_write(ax, PROTECT), 2),
                 "kernel32.dll!VirtualAlloc": (lambda m, mu: mu.reg_write(ax, arg(mu, 0)), 4)})


def apply(w, *memories):
    for memory in memories:
        for a, b in memory.items():
            w.code(a, b)


def call(ctx, name, args, before, fakes=None, setup=None):
    def run(w):
        apply(w, before)
        if setup:
            setup(w)
    got = ctx.m.call(ctx.enhanced(name), args, "void", run, ctx.hooks(fakes or {}))
    assert not (isinstance(got[0], str) and got[0]), (name, got[0])
    return {**before, **got[2]}


def text(memory, va, length):
    return b"".join(memory.get(a, b"") or b"" for a in range(va, va + length))


def exe_bytes(ctx, memory, va, length):
    return b"".join(memory.get(a) or bytes(ctx.m.mu.mem_read(a, 1)) for a in range(va, va + length))


def changed(ctx, memory):
    """The exe's instructions in `memory` that differ from the original's (its data left out)."""
    return {a for a, b in memory.items() if EXE <= a < 0x140700000 and bytes(ctx.m.mu.mem_read(a, 1)) != b}


def install(ctx):
    setup_imports(ctx)
    return call(ctx, "SV_AiSteps_Install", [], {})


def frame(ctx, before, time, rate, runs=None, extra=None, setup=None):
    fakes = {"Dvar_FindVar": lambda mu: RATE, "Dvar_GetInt": lambda mu: rate, **(extra or {})}
    hooks = ctx.hooks(fakes)
    hooks[0x14029E990] = lambda mu: (runs.append(("frame", arg(mu, 0) & 0xFFFFFFFF)) if runs is not None else None) or 0

    def run(w):
        apply(w, before)
        if setup:
            setup(w)
    got = ctx.m.call(ctx.enhanced("SV_AiSteps_RunFrame"), [time], "void", run, hooks)
    assert not (isinstance(got[0], str) and got[0]), got[0]
    return {**before, **got[2]}


def decode(code, va):
    return next(CS.disasm(code, va))


def number(ctx, ins):
    at = ins.address + ins.size + next(o.mem.disp for o in ins.operands if o.type == capstone.x86.X86_OP_MEM)
    return at, struct.unpack("<f", bytes(ctx.m.mu.mem_read(at, 4)))[0]


def check_installed(ctx):
    memory = install(ctx)
    if ctx.build == "t6mp_msstore":
        assert not changed(ctx, memory), sorted(map(hex, changed(ctx, memory)))[:4]
        return
    got = changed(ctx, memory)
    assert got and all(FRAME_CALL <= a < FRAME_CALL + 5 for a in got), sorted(map(hex, got))
    ins = decode(exe_bytes(ctx, memory, FRAME_CALL, 5), FRAME_CALL)
    to = decode(bytes(ctx.m.mu.mem_read(ins.operands[0].imm, 6)), ins.operands[0].imm)  # jmp [rip]
    target, = struct.unpack("<Q", bytes(ctx.m.mu.mem_read(to.address + 6, 8)))
    assert ins.mnemonic == "call" and target == ctx.enhanced("SV_AiSteps_RunFrame"), (str(ins), hex(target))
    assert changed(ctx, frame(ctx, memory, 1000, 20)) == got  # at 20, nothing more


def check_numbers(ctx):
    if ctx.build == "t6mp_msstore":
        return
    installed = install(ctx)
    on = frame(ctx, installed, 1000, 100)
    left = changed(ctx, on) - changed(ctx, installed)

    def pair(va):
        old = decode(bytes(ctx.m.mu.mem_read(va, 16)), va)
        left.difference_update(range(va, va + old.size))
        return old, decode(exe_bytes(ctx, on, va, 16), va)
    for va, how in NUMBERS.items():
        old, new = pair(va)
        assert (old.mnemonic, old.size, old.op_str.split(",")[0]) == (new.mnemonic, new.size, new.op_str.split(",")[0]), str(new)
        (_, was), (at, now) = number(ctx, old), number(ctx, new)
        assert NEARBY <= at < NEARBY + 0x1000 and at % 16 == 0
        assert math.isclose(now, WANT[how](was), rel_tol=2e-6), (hex(va), was, now, how)
    for va in WAITS:
        old, new = pair(va)
        assert (old.mnemonic, old.op_str, new.mnemonic, new.op_str) == ("add", "eax, 0x32", "add", "eax, 0xa"), str(new)
    old, new = pair(FRAME_MSEC)
    assert (old.op_str, new.op_str) == ("dword ptr [rsi + 0x1e38], 0x32", "dword ptr [rsi + 0x1e38], 0xa"), str(new)
    left.difference_update(range(HALF_SECOND, HALF_SECOND_END))  # check_half_second

    # the animation's two: an actor (rbx's gentity_t.actor, 160h) takes 0.01 s, everything else keeps the frame's
    ins = decode(exe_bytes(ctx, on, ANIM_INIT_CALL, 5), ANIM_INIT_CALL)
    load = decode(exe_bytes(ctx, on, ANIM_LOAD, 5), ANIM_LOAD)
    left.difference_update(range(ANIM_INIT_CALL, ANIM_INIT_CALL + 5))
    left.difference_update(range(ANIM_LOAD, ANIM_LOAD + 8))
    assert exe_bytes(ctx, on, ANIM_LOAD + 5, 3) == b"\x90" * 3 and ins.mnemonic == load.mnemonic == "call"
    for actor, want in ((0, 0.05), (0x1234, 0.01)):
        for va, register in ((ins.operands[0].imm, x86.UC_X86_REG_XMM3), (load.operands[0].imm, x86.UC_X86_REG_XMM2)):
            mu = unicorn.Uc(unicorn.UC_ARCH_X86, unicorn.UC_MODE_64)
            mu.mem_map(NEARBY, 0x10000)
            mu.mem_write(NEARBY, bytes(ctx.m.mu.mem_read(NEARBY, 0x1000)))
            mu.mem_map(ANIM_INIT & ~0xFFF, 0x1000)
            mu.mem_write(NEARBY + 0x9000 + 0x160, struct.pack("<Q", actor))
            stop = NEARBY + 0xA000
            mu.mem_write(NEARBY + 0xB000, struct.pack("<Q", stop))
            mu.reg_write(x86.UC_X86_REG_RSP, NEARBY + 0xB000)
            mu.reg_write(x86.UC_X86_REG_RBX, NEARBY + 0x9000)
            mu.reg_write(register, struct.unpack("<I", struct.pack("<f", 0.05))[0])
            init = register == x86.UC_X86_REG_XMM3
            mu.emu_start(va, ANIM_INIT if init else stop, count=20)
            assert mu.reg_read(x86.UC_X86_REG_RIP) == (ANIM_INIT if init else stop)
            got, = struct.unpack("<f", struct.pack("<I", mu.reg_read(register) & 0xFFFFFFFF))
            assert math.isclose(got, want, rel_tol=1e-6), (actor, got)
    assert not left, sorted(map(hex, left))  # nothing changed that isn't checked here

    off = frame(ctx, on, 1050, 20)
    assert changed(ctx, off) == changed(ctx, installed)


def check_half_second(ctx):
    if ctx.build == "t6mp_msstore":
        return
    on = frame(ctx, install(ctx), 1000, 100)
    size = HALF_SECOND_END - HALF_SECOND
    old = bytes(ctx.m.mu.mem_read(HALF_SECOND, size))
    new = exe_bytes(ctx, on, HALF_SECOND, size)
    time_at = HALF_SECOND + 5 + 6 + struct.unpack("<i", old[7:11])[0]
    assert time_at == symbols.resolve(ctx.build, "level")[0] + 0x7D0

    def starts(code, step):
        mu = unicorn.Uc(unicorn.UC_ARCH_X86, unicorn.UC_MODE_64)
        mu.mem_map(HALF_SECOND & ~0xFFF, 0x2000)
        mu.mem_map(time_at & ~0xFFF, 0x1000)
        mu.mem_write(HALF_SECOND, code)
        out = []
        for time in list(range(0, 3000, step)) + list(range(7200000, 7202000, step)):
            mu.mem_write(time_at, struct.pack("<i", time))
            mu.emu_start(HALF_SECOND, HALF_SECOND_END)
            if mu.reg_read(x86.UC_X86_REG_EFLAGS) & 0x40:
                out.append(time)
        return out
    want = list(range(0, 3000, 500)) + list(range(7200000, 7202000, 500))
    assert starts(old, 50) == want
    assert starts(new, 10) == want, starts(new, 10)[:8]


def check_steps(ctx):
    if ctx.build == "t6mp_msstore":
        return
    rng = random.Random(0x163)
    va = lambda name: symbols.resolve(ctx.build, name)[0]
    level, entities, clock, objects, handles = (va(n) for n in ("level", "g_entities", "level_bgs", "objBuf", "serverObjMap"))
    installed = install(ctx)
    size = 0x368
    for _ in range(12):
        actors = sorted(rng.sample(range(20), rng.choice([0, 1, 5])))
        used = set(actors) | set(rng.sample(range(20), 6))
        time = 50 * rng.randrange(20, 4000)
        log = []

        def world(w, now=time):
            w.write(level + 0x7CC, struct.pack("<iiii", 77, now, now - 50, 50))
            w.write(level + 0x1484, struct.pack("<i", -1))
            w.write(clock + 0x20, struct.pack("<iii", now, now, 50))
            w.write(level + 0x14, struct.pack("<i", 20))
            for i in range(20):
                w.write(entities + i * size, struct.pack("<i", i))
                w.write(entities + i * size + 0x160, struct.pack("<Q", OBJECTS + 0x10000 + i * 0x4000 if i in actors else 0))
                w.write(entities + i * size + 0xFB, bytes([i in used]))

        def clocks(mu):
            t, p, f = struct.unpack("<iii", bytes(mu.mem_read(level + 0x7D0, 12)))
            assert struct.unpack("<iii", bytes(mu.mem_read(clock + 0x20, 12))) == (t, t, f) and (p, f) == (t - 10, 10)
            return t - time

        def ran(mu):
            i = (arg(mu, 0) - entities) // size
            assert struct.unpack("<i", bytes(mu.mem_read(entities + i * size + 0x1B8, 4)))[0] == 76
            log.append((clocks(mu), i))
        fakes = {"G_RunFrameForEntity": ran, "XAnimUpdateOldTime": lambda mu: clocks(mu),
                 "G_DObjUpdateServerTime": lambda mu: log.append((clocks(mu), "anim", (arg(mu, 0) - entities) // size))}
        ran_frames = []
        memory = frame(ctx, installed, time, 100, ran_frames, fakes, lambda w: world(w, time - 50))
        assert ran_frames == [("frame", time)] and not log  # just switched on: no steps to catch up with
        expect, at = [], 0
        for msec in sorted(rng.choices(range(1, 50), k=rng.randrange(0, 7))):
            log.clear()
            memory = call(ctx, "SV_AiSteps_Run", [msec], memory, fakes, world)
            due = [s for s in range(10, 50, 10) if at < s <= msec]
            at = max([at] + due)
            expect = [e for s in due for e in [(s, "anim", i) for i in actors] + [(s, i) for i in actors]]
            assert log == expect, (msec, log[:6], expect[:6])
            for a, fmt, want in ((level + 0x7CC, "<iiii", (77, time, time - 50, 50)), (level + 0x1484, "<i", (-1,)),
                                 (clock + 0x20, "<iii", (time, time, 50))):
                got = exe_bytes(ctx, memory, a, struct.calcsize(fmt)) if a in memory else struct.pack(fmt, *want)
                assert struct.unpack(fmt, got) == want, hex(a)
        log.clear()
        runs = []
        frame(ctx, memory, time + 50, 100, runs, fakes, world)
        assert runs == [("frame", time + 50)]
        assert sorted({e[0] for e in log}) == ([s for s in range(10, 50, 10) if s > at] if actors else []), (at, log)


CHECKS = [check_installed, check_numbers, check_half_second, check_steps]
