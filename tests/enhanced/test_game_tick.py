"""P0163: the whole game on one 10 ms tick on maps started with sv_snapshotRate above 20 (Store ZM;
enhanced/server_mp/game_tick.cpp).

- include/enhanced/tick_edits.h is what records/tick-sites.tsv gives, for both builds, and every address in it is an
  instruction of the exe holding the number its rule expects.
- Installing changes two instructions of the exe, the calls of G_RunFrame and G_InitGame, and in MP nothing at all.
- A map started above 20: each listed instruction, decoded again from the exe, is the same instruction with the same
  registers and its number is the tick's. A map started at 20: every other byte of the exe is the original's.
- "A new half second" is found once every 500 ms, at the same times, by the original's 50 ms thinks and by 10 ms ones.
- A script's wait is five times the frames on the server, unchanged for the client's scripts.
- A touched trigger tells its script at once and then every 50 ms, each pair on its own; touches the same.
- A mover's history reaches back 1.45 s, its two newest places a tick apart; the exe's own lookup finds the mover where it
  was at any time in it. The list of what moved is empty at the start of every tick.
- G_RunFrame runs once for each 10 ms of the game's time, in order, however the network loop's calls fall.
"""
import functools
import math
import random
import struct
import subprocess
import sys
from pathlib import Path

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
CS = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
CS.detail = True

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools/recon"))
import tick_edits  # noqa: E402

# the places game_tick.cpp changes, by build
PLACES = {
    "t6mp_msstore": dict(
        FRAME_CALL=0x1403D8705, RUN_FRAME=0x1402A0510, INIT_CALL=0x1403D1D6B, INIT_GAME=0x14029BF20,
        TRIGGER_CALL=0x1403061F9, TRIGGER=0x140305FF0, TOUCH_TEST=0x140259C43, SCRIPTS_RUNNING=0x142483E20,
        WAIT=0x1405164C2, LEAN=0x140316ACC, HALF_SECOND=0x14052B669, HALF_SECOND_END=0x14052B698, MOMENTUM=0x14052D31C,
        MOVED_COUNT=0x14265E8BC, MOVER_TREE=0x143039A18, MOVER_AT=0x1406F4680,
        NOTE_CALLS=(0x1402B1F06, 0x1402B284F, 0x1402B2B4C, 0x1405249BD)),
    "t6zm_msstore": dict(
        FRAME_CALL=0x1403D8915, RUN_FRAME=0x14029E990, INIT_CALL=0x1403D1E1B, INIT_GAME=0x14029A450,
        TRIGGER_CALL=0x1403063D9, TRIGGER=0x1403061D0, TOUCH_TEST=0x140258703, SCRIPTS_RUNNING=0x142481EA0,
        WAIT=0x140517652, LEAN=0x14031719C, HALF_SECOND=0x14052CD41, HALF_SECOND_END=0x14052CD70, MOMENTUM=0,
        MOVED_COUNT=0x14265C93C, MOVER_TREE=0x143037A98, MOVER_AT=0x1406F1C80,
        NOTE_CALLS=(0x1402B0526, 0x1402B0E6F, 0x1402B116C, 0x140525F6D)),
}
WAIT_SIZE, WAIT_BP, LEAN_SIZE, MOMENTUM_SIZE = 14, 0x74, 12, 8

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
    return call(ctx, "SV_GameTick_Install", [], {})


def start_map(ctx, before, rate):
    """SV_InitGameVM's call of G_InitGame, with sv_snapshotRate at `rate`."""
    seen = []
    hooks = ctx.hooks({"Dvar_FindVar": lambda mu: RATE, "Dvar_GetInt": lambda mu: rate})
    hooks[INIT_GAME] = lambda mu: seen.append([arg(mu, i) & 0xFFFFFFFF for i in range(4)] + [
        struct.unpack("<i", bytes(mu.mem_read(mu.reg_read(x86.UC_X86_REG_RSP) + 0x28, 4)))[0]])
    got = ctx.m.call(ctx.enhanced("SV_GameTick_InitGame"), [1000, 7, 1, 0, 3], "void", lambda w: apply(w, before), hooks)
    assert not (isinstance(got[0], str) and got[0]), got[0]
    assert seen == [[1000, 7, 1, 0, 3]], seen
    return {**before, **got[2]}


def decode(code, va):
    return next(CS.disasm(code, va))


def number(ctx, ins):
    at = ins.address + ins.size + next(o.mem.disp for o in ins.operands if o.type == capstone.x86.X86_OP_MEM)
    return at, struct.unpack("<f", bytes(ctx.m.mu.mem_read(at, 4)))[0]


def jump(ctx, memory, va):
    """Where a call of the exe at `va` goes by way of its jmp [rip]."""
    ins = decode(exe_bytes(ctx, memory, va, 5), va)
    assert ins.mnemonic == "call", str(ins)
    to = ins.operands[0].imm
    assert bytes(ctx.m.mu.mem_read(to, 6)) == b"\xFF\x25\0\0\0\0"
    return struct.unpack("<Q", bytes(ctx.m.mu.mem_read(to + 6, 8)))[0]


def check_installed(ctx):
    memory = install(ctx)
    got = changed(ctx, memory)
    calls = {FRAME_CALL: "SV_GameTick_RunFrame", INIT_CALL: "SV_GameTick_InitGame"}
    assert got <= {a for call_at in calls for a in range(call_at, call_at + 5)}, sorted(map(hex, got))
    for va, name in calls.items():
        assert jump(ctx, memory, va) == ctx.enhanced(name), name
    assert changed(ctx, start_map(ctx, memory, 20)) == got  # at 20, nothing more


def check_numbers(ctx):
    installed = install(ctx)
    on = start_map(ctx, installed, 100)
    left = changed(ctx, on) - changed(ctx, installed)

    def pair(va):
        old = decode(bytes(ctx.m.mu.mem_read(va, 16)), va)
        left.difference_update(range(va, va + old.size))
        return old, decode(exe_bytes(ctx, on, va, 16), va)
    for row in tick_edits.sites(ctx.build):
        va, rule = int(row["va"], 16), row["rule"]
        if HALF_SECOND <= va < HALF_SECOND_END:
            continue  # check_half_second
        old, new = pair(va)
        assert (old.mnemonic, old.size, old.op_str.split(",")[0]) == (new.mnemonic, new.size, new.op_str.split(",")[0]) or \
            rule == "ms", str(new)
        if rule == "ms":
            assert old.mnemonic == new.mnemonic and new.op_str == old.op_str.replace("0x32", "0xa") != old.op_str, str(new)
        elif "rip" in old.op_str:
            (_, was), (at, now) = number(ctx, old), number(ctx, new)
            assert NEARBY <= at < NEARBY + 0x1000 and at % 16 == 0
            assert math.isclose(now, tick_edits.RULES[rule](was), rel_tol=2e-6), (hex(va), was, now, rule)
        else:
            was, now = (struct.unpack("<f", bytes(i.bytes)[-4:])[0] for i in (old, new))
            assert math.isclose(now, tick_edits.RULES[rule](was), rel_tol=2e-6), (hex(va), was, now, rule)
    left.difference_update(range(HALF_SECOND, HALF_SECOND_END))

    assert jump(ctx, on, TRIGGER_CALL) == ctx.enhanced("SV_GameTick_Trigger")
    for at, size in ((TRIGGER_CALL, 5), (TOUCH_TEST, 7), (WAIT, WAIT_SIZE), (LEAN, LEAN_SIZE), (MOMENTUM, MOMENTUM_SIZE)):  # the checks below
        left.difference_update(range(at, at + size))
    for at in NOTE_CALLS:
        assert jump(ctx, on, at) == ctx.enhanced("SV_GameTick_NoteMover")
        left.difference_update(range(at, at + 5))
    assert not left, sorted(map(hex, left))  # nothing changed that isn't checked here

    off = start_map(ctx, on, 20)
    assert changed(ctx, off) == changed(ctx, installed)


def check_half_second(ctx):
    on = start_map(ctx, install(ctx), 100)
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


def check_wait(ctx):
    on = start_map(ctx, install(ctx), 100)

    def run(code, client, clock, frames):
        mu = unicorn.Uc(unicorn.UC_ARCH_X86, unicorn.UC_MODE_64)
        mu.mem_map(WAIT & ~0xFFF, 0x2000)
        mu.mem_write(WAIT, code)
        mu.mem_map(NEARBY, 0x10000)
        mu.mem_write(NEARBY, bytes(ctx.m.mu.mem_read(NEARBY, 0x1000)))
        bp, sp = NEARBY + 0x9000, NEARBY + 0xB000
        mu.mem_write(bp - WAIT_BP, struct.pack("<i", frames))
        kept = {x86.UC_X86_REG_RBP: bp, x86.UC_X86_REG_RSP: sp, x86.UC_X86_REG_R15: client, x86.UC_X86_REG_RCX: client,
                x86.UC_X86_REG_RDX: 0x11, x86.UC_X86_REG_R8: 0x22, x86.UC_X86_REG_R9: 0x33, x86.UC_X86_REG_RSI: 0x44}
        for reg, value in {**kept, x86.UC_X86_REG_RDI: clock, x86.UC_X86_REG_RAX: 0x5566778899}.items():
            mu.reg_write(reg, value)
        mu.emu_start(WAIT, WAIT + WAIT_SIZE, count=40)
        assert mu.reg_read(x86.UC_X86_REG_RIP) == WAIT + WAIT_SIZE
        assert all(mu.reg_read(reg) == value for reg, value in kept.items())
        assert struct.unpack("<Q", bytes(mu.mem_read(sp + 0x28, 8)))[0] == 0x5566778899
        return mu.reg_read(x86.UC_X86_REG_RDI)
    old, new = bytes(ctx.m.mu.mem_read(WAIT, WAIT_SIZE)), exe_bytes(ctx, on, WAIT, WAIT_SIZE)
    for frames in (0, 1, 2, 20, 1200, 72000):
        for clock in (5, 123456, 0xFFFFF0):
            assert run(new, 0, clock, frames) == clock + frames * 5 & 0xFFFFFF
            assert run(new, 1, clock, frames) == run(old, 1, clock, frames) == clock + frames & 0xFFFFFF


def check_lean(ctx):
    """The mean of two speeds is still half their sum, whatever the smoothing left in xmm4, and the flags pass through."""
    on = start_map(ctx, install(ctx), 100)

    def run(code, xmm4):
        mu = unicorn.Uc(unicorn.UC_ARCH_X86, unicorn.UC_MODE_64)
        mu.mem_map(LEAN & ~0xFFF, 0x1000)
        mu.mem_write(LEAN, code)
        mu.mem_map(NEARBY, 0x10000)
        mu.mem_write(NEARBY, bytes(ctx.m.mu.mem_read(NEARBY, 0x1000)))
        mu.reg_write(x86.UC_X86_REG_RSP, NEARBY + 0xB000)
        for reg, value in ((x86.UC_X86_REG_XMM1, 3.0), (x86.UC_X86_REG_XMM2, -7.0), (x86.UC_X86_REG_XMM3, 0.25),
                           (x86.UC_X86_REG_XMM4, xmm4)):
            mu.reg_write(reg, struct.unpack("<I", struct.pack("<f", value))[0])
        mu.reg_write(x86.UC_X86_REG_EFLAGS, 0x41)
        mu.emu_start(LEAN, LEAN + LEAN_SIZE, count=20)
        assert mu.reg_read(x86.UC_X86_REG_RIP) == LEAN + LEAN_SIZE and mu.reg_read(x86.UC_X86_REG_EFLAGS) & 0x41 == 0x41
        return [struct.unpack("<f", struct.pack("<I", mu.reg_read(r) & 0xFFFFFFFF))[0] for r in (
            x86.UC_X86_REG_XMM1, x86.UC_X86_REG_XMM2, x86.UC_X86_REG_XMM3, x86.UC_X86_REG_XMM4)]
    old, new = bytes(ctx.m.mu.mem_read(LEAN, LEAN_SIZE)), exe_bytes(ctx, on, LEAN, LEAN_SIZE)
    assert run(old, 0.5) == run(new, 0.125) == [1.5, -3.5, 0.125, 0.5]


def check_momentum(ctx):
    """An MP actor keeps the fifth root of the share of its direction it kept a think, and nothing else is touched."""
    if not MOMENTUM:
        return
    on = start_map(ctx, install(ctx), 100)
    xmm = lambda mu, r: struct.unpack("<f", struct.pack("<I", mu.reg_read(r) & 0xFFFFFFFF))[0]
    ctx.imports({"api-ms-win-crt-math-l1-1-0.dll!powf": (lambda m, mu: mu.reg_write(x86.UC_X86_REG_XMM0, struct.unpack(
        "<I", struct.pack("<f", xmm(mu, x86.UC_X86_REG_XMM0) ** xmm(mu, x86.UC_X86_REG_XMM1)))[0]), 2)})
    for share in (0.001, 0.25, 0.5, 0.9, 0.999):
        got = ctx.m.call(ctx.enhanced("SV_GameTick_Momentum"), [("f", share)], "float", lambda w: apply(w, on), {})[0]
        assert isinstance(got, float), got
        assert math.isclose(got ** 5, share, rel_tol=1e-5), (share, got)
    mu = unicorn.Uc(unicorn.UC_ARCH_X86, unicorn.UC_MODE_64)
    mu.mem_map(MOMENTUM & ~0xFFF, 0x1000)
    mu.mem_write(MOMENTUM, exe_bytes(ctx, on, MOMENTUM, MOMENTUM_SIZE))
    mu.mem_map(NEARBY, 0x10000)
    mu.mem_write(NEARBY, bytes(ctx.m.mu.mem_read(NEARBY, 0x1000)))
    to = decode(exe_bytes(ctx, on, MOMENTUM, 5), MOMENTUM).operands[0].imm
    slot = to + 32
    assert struct.unpack("<Q", bytes(mu.mem_read(slot, 8)))[0] == ctx.enhanced("SV_GameTick_Momentum")
    mu.mem_write(slot, struct.pack("<Q", NEARBY + 0xE000))
    mu.mem_write(NEARBY + 0xE000, b"\xF3\x0F\x58\xC0\xC3")  # addss xmm0, xmm0; ret
    bits = lambda f: struct.unpack("<I", struct.pack("<f", f))[0]
    mu.reg_write(x86.UC_X86_REG_RSP, NEARBY + 0xB000)
    mu.reg_write(x86.UC_X86_REG_XMM9, bits(0.375))
    aligned = []
    mu.hook_add(unicorn.UC_HOOK_CODE, lambda m, a, n, _: aligned.append(m.reg_read(x86.UC_X86_REG_RSP) % 16), None,
                NEARBY + 0xE000, NEARBY + 0xE000)
    mu.emu_start(MOMENTUM, MOMENTUM + MOMENTUM_SIZE, count=30)
    assert mu.reg_read(x86.UC_X86_REG_RIP) == MOMENTUM + MOMENTUM_SIZE and mu.reg_read(x86.UC_X86_REG_RSP) == NEARBY + 0xB000
    assert aligned == [8]
    assert all(mu.reg_read(r) & 0xFFFFFFFF == bits(0.75) for r in (x86.UC_X86_REG_XMM1, x86.UC_X86_REG_XMM2, x86.UC_X86_REG_XMM9))


def told(ctx, name, kinds):
    """Calls `name` for pairs of entities over time; the pairs that got through, with their times."""
    level = symbols.resolve(ctx.build, "level")[0]
    memory = start_map(ctx, install(ctx), 100)
    rng = random.Random(0x7011)
    last, pairs = {}, [(rng.randrange(1024), rng.randrange(18)) for _ in range(6)] + [(1023, 1022), (0, 0)]
    for time in range(5000, 5400, 10):
        for a, b in rng.sample(pairs, 5):
            through = []

            def world(w):
                w.write(level + 0x7D0, struct.pack("<i", time))
                w.write(SCRIPTS_RUNNING, struct.pack("<i", 1))
                w.write(OBJECTS, struct.pack("<i", a))
                w.write(OBJECTS + 0x400, struct.pack("<i", b))
            hooks = {TRIGGER: lambda mu: through.append((arg(mu, 0), arg(mu, 1)))}
            got = ctx.m.call(ctx.enhanced(name), [OBJECTS, OBJECTS + 0x400], "int", lambda w: (apply(w, memory), world(w)), hooks)
            memory = {**memory, **got[2]}
            due = (a, b) not in last or time - last[a, b] >= 50
            assert (bool(through) if kinds == "call" else bool(got[0])) == due, (name, time, a, b, last.get((a, b)))
            assert not through or through == [(OBJECTS, OBJECTS + 0x400)]
            if due:
                last[a, b] = time


def check_trigger(ctx):
    told(ctx, "SV_GameTick_Trigger", "call")


def check_touch(ctx):
    told(ctx, "SV_GameTick_Touch", "value")
    on = start_map(ctx, install(ctx), 100)
    code = exe_bytes(ctx, on, TOUCH_TEST, 7)
    ins = list(CS.disasm(code, TOUCH_TEST))
    assert [(i.mnemonic, i.op_str) for i in ins[1:]] == [("test", "eax, eax")] and ins[0].mnemonic == "call"
    to = ins[0].operands[0].imm
    first = list(CS.disasm(bytes(ctx.m.mu.mem_read(to, 6)), to))  # rdi and rsi, the two entities, as arguments
    assert [(i.mnemonic, i.op_str) for i in first] == [("mov", "rcx, rdi"), ("mov", "rdx, rsi")]
    assert struct.unpack("<Q", bytes(ctx.m.mu.mem_read(to + 12, 8)))[0] == ctx.enhanced("SV_GameTick_Touch")
    memory = {k: v for k, v in on.items()}
    got = ctx.m.call(ctx.enhanced("SV_GameTick_Touch"), [OBJECTS, OBJECTS + 0x400], "int", lambda w: apply(w, memory), {})
    assert got[0] == 0  # no scripts running


def check_movers(ctx):
    on = start_map(ctx, install(ctx), 100)
    ent, node, history, other = OBJECTS, OBJECTS + 0x1000, OBJECTS + 0x1100, OBJECTS + 0x1800
    origin, angles = OBJECTS + 0x1900, OBJECTS + 0x1910

    def place(t):
        return 3000 * math.sin(t / 900), 0.21 * t, 64 + t % 7  # a bus's 211 units a second, and turning

    def run(name, args, memory):
        got = ctx.m.call(ctx.enhanced(name) if isinstance(name, str) else name, args, "void", lambda w: apply(w, memory), {})
        assert not (isinstance(got[0], str) and got[0]), got[0]
        return {**memory, **got[2]}

    def entries(memory):
        raw = exe_bytes(ctx, memory, history, 0x384)
        newest, = struct.unpack_from("<i", raw, 0x380)
        return [struct.unpack_from("<6fi", raw, (newest - i) % 32 * 0x1C) for i in range(32)]

    memory = dict(on)

    def put(va, data):
        memory.update({va + i: data[i:i + 1] for i in range(len(data))})
    put(ent, struct.pack("<iii", 5, 0, -1))  # its number; the field the original tests
    put(MOVER_TREE, struct.pack("<Q", other))
    put(other, struct.pack("<QQQQ", 0, (ent & 0xFFFFFFFF) + 8, node, 0))  # the root: another entity's, above this one
    put(node, struct.pack("<QQQQ", history, ent & 0xFFFFFFFF, 0, 0))
    put(history, struct.pack("<6fi", *place(1000), 0, 0, 0, 1000) * 32 + struct.pack("<i", 0))
    for t in range(1010, 5000, 10):
        put(origin, struct.pack("<3f", *place(t)))
        put(angles, struct.pack("<3f", 0, t / 100, 0))
        memory = run("SV_GameTick_NoteMover", [ent, origin, angles, t], memory)
        if t % 130 and t < 4900:
            continue
        got = entries(memory)
        times = [e[6] for e in got]
        assert times[0] == t and times[1] == t - 10, times
        assert all(0 <= a - b <= 50 for a, b in zip(times, times[1:])), times
        assert times[-1] <= max(t - 1450, 1000), (t, times)
        for e in got:
            assert all(abs(a - b) < 1e-2 for a, b in zip(e[:3], place(e[6]))), e
    for back in (0, 5, 10, 47, 320, 700, 1111, 1440):  # the exe's own lookup
        found = run(MOVER_AT, [history, 4990 - back, origin, angles], memory)
        x, y, _ = struct.unpack("<3f", exe_bytes(ctx, found, origin, 12))
        assert abs(x - place(4990 - back)[0]) < 1.5 and abs(y - place(4990 - back)[1]) < 1e-2, (back, x, y)

    before = entries(memory)  # an entity the original doesn't note: nothing changes
    put(ent + 8, struct.pack("<i", 1))
    memory = run("SV_GameTick_NoteMover", [ent, origin, angles, 5000], memory)
    assert entries(memory) == before


def check_steps(ctx):
    rng = random.Random(0x163)
    level, svs = (symbols.resolve(ctx.build, n)[0] for n in ("level", "svs"))
    installed = install(ctx)
    svs_time = svs + 0xB84
    for rate in (20, 100):
        memory = start_map(ctx, installed, rate)
        now, frame_time, ran = 1000, 1000, []

        def g_run_frame(mu):
            nonlocal now
            time = arg(mu, 0) & 0xFFFFFFFF
            assert struct.unpack("<i", bytes(mu.mem_read(svs_time, 4)))[0] == time
            assert bytes(mu.mem_read(MOVED_COUNT, 4)) == b"\0" * 4
            mu.mem_write(level + 0x7D0, struct.pack("<i", time))
            now = time
            ran.append(time)

        def run(name, args, svs_now):
            def setup(w):
                apply(w, memory)
                w.write(level + 0x7D0, struct.pack("<i", now))
                w.write(svs_time, struct.pack("<i", svs_now))
                w.write(MOVED_COUNT, struct.pack("<i", 3))
            got = ctx.m.call(ctx.enhanced(name), args, "void", setup, {RUN_FRAME: g_run_frame})
            assert not (isinstance(got[0], str) and got[0]), got[0]
            assert struct.unpack("<i", exe_bytes(ctx, got[2], svs_time, 4))[0] == svs_now or svs_time not in got[2]
        for _ in range(25):
            at = 0
            for msec in sorted(rng.choices(range(1, 60), k=rng.randrange(0, 6))):
                before = len(ran)
                run("SV_GameTick_Run", [msec], frame_time)
                due = [frame_time + t for t in range(10, 50, 10) if at < t <= msec] if rate > 20 else []
                at = max(at, *(t - frame_time for t in due), 0)
                assert ran[before:] == due, (msec, ran[before:], due)
            frame_time += 50
            run("SV_GameTick_RunFrame", [frame_time], frame_time)
        assert ran == list(range(1000 + (10 if rate > 20 else 50), frame_time + 1, 10 if rate > 20 else 50))


def check_header(ctx):
    run = subprocess.run([sys.executable, str(ROOT / "tools/recon/tick_edits.py"), "--check"], capture_output=True, text=True)
    assert run.returncode == 0, run.stderr


def at_places(check):
    @functools.wraps(check)
    def run(ctx):
        globals().update(PLACES[ctx.build])
        check(ctx)
    return run


CHECKS = [at_places(c) for c in (check_header, check_installed, check_numbers, check_half_second, check_wait, check_lean,
                                 check_momentum, check_trigger, check_touch, check_movers, check_steps)]
