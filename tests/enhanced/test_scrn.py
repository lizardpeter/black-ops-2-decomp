"""P0021 (B0049): the menus' and loading screens' frame rates are settings (Store MP and ZM).

SCR_UpdateScreen in the enhanced build against the original, with test_cl_scrn_mp.py's models of its calls:
- in a game (CA_ACTIVE) and on every path after the cap, it does exactly what the original does;
- the settings are registered as com_menuMaxFps and com_loadingMaxFps, both default 240, 0 to 1000;
- with a cap of 0 the screen is updated on every call below CA_ACTIVE, however soon after the last (the original
  skips calls within 16 or 33 ms), and the update is the original's;
- with a cap of N, half a second of calls every 500 us updates the screen N / 2 times (within one), the menus' cap below
  CA_LOADING and the loading screens' from it, and a held-back call gives the CPU away (Sleep(0)) and does nothing else.
"""
import struct

from unicorn import x86_const as x86

import test_cl_scrn_mp as sc
from harness import TLS_BLOCK
from test_mouse import _map, read

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0021"
QPC_HZ = 10_000_000
T = {}
DVAR_FAKES = 0x31000000 + 0x1F8000  # in the harness's OBJECTS region
LOG_SIZE, THREAD_ID = 0x1000, 0x7D  # of test_cl_scrn_mp.py's log
DVARS = ["com_loadingMaxFps", "com_menuMaxFps"]


def qpc(m, mu):
    mu.mem_write(mu.reg_read(x86.UC_X86_REG_RCX), struct.pack("<q", T["us"] * 10))
    mu.reg_write(x86.UC_X86_REG_RAX, 1)


def qpf(m, mu):
    mu.mem_write(mu.reg_read(x86.UC_X86_REG_RCX), struct.pack("<q", QPC_HZ))
    mu.reg_write(x86.UC_X86_REG_RAX, 1)


IMPORTS = dict(sc.IMPORTS, **{"kernel32.dll!QueryPerformanceCounter": (qpc, 1),
                              "kernel32.dll!QueryPerformanceFrequency": (qpf, 1)})


def _cstr(mu, va):
    return bytes(mu.mem_read(va, 64)).split(b"\0")[0].decode()


def register_int(mu):
    name = _cstr(mu, mu.reg_read(x86.UC_X86_REG_RCX))
    value = mu.reg_read(x86.UC_X86_REG_RDX) & 0xFFFFFFFF
    lo, hi = mu.reg_read(x86.UC_X86_REG_R8) & 0xFFFFFFFF, mu.reg_read(x86.UC_X86_REG_R9) & 0xFFFFFFFF
    sp = mu.reg_read(x86.UC_X86_REG_RSP)
    flags = struct.unpack("<I", bytes(mu.mem_read(sp + 0x28, 4)))[0]
    T["registered"][name] = (value, lo, hi, flags)
    ptr = DVAR_FAKES + 0x80 * DVARS.index(name)
    mu.mem_write(ptr, b"\0" * 0x68)
    mu.mem_write(ptr + 0x18, struct.pack("<I", 6))  # DVAR_TYPE_INT
    mu.mem_write(ptr + 0x20, struct.pack("<i", T["caps"].get(name, value)))
    return ptr


FAKES = dict(sc.FAKES, _Dvar_RegisterInt=register_int)


def params(**kw):
    p = {"called": 0, "time": 100000, "last": 100000 - 1000, "init": 1, "base": 0, "flags": 0, "state": 10,
         "resize": 0, "resize_sleeps": 1, "tid": 0x111, "cached": 0x111, "main": 0x111, "events": [], "cgs": 1,
         "error": 0, "blocking": None, "scr": 1, "nesting": 0, "lui": 0}
    p.update(kw)
    return p


def enhanced_setup(ctx, p, us, caps, next_screen=0, frequency=0):
    dll = _map(ctx)
    base = sc.setup(ctx.build, p)

    def run(w):
        base(w)
        T.update(us=us, caps=caps)
        for name in DVARS:
            w.write(dll[name], b"\0" * 8)
        w.write(dll["s_nextScreen"], struct.pack("<q", next_screen))
        w.write(dll["s_screenFrequency"], struct.pack("<q", frequency))
    return run


def call(ctx, fn, setup):
    T.setdefault("registered", {})
    got = ctx.m.call(fn, [], "void", setup, ctx.hooks(FAKES), ctx.hooks(sc.OBSERVE))
    assert not isinstance(got[0], str), got[0]
    return got


def drew(ctx, got):
    frame = ctx.original("SCR_UpdateFrame")
    return any(c[0] == frame for c in got[3])


def check_registration_defaults(ctx):
    ctx.imports(IMPORTS)
    T["registered"] = {}
    call(ctx, ctx.enhanced("SCR_UpdateScreen"), enhanced_setup(ctx, params(state=0), 1_000_000, {}))
    assert T["registered"] == {"com_menuMaxFps": (240, 0, 1000, 1), "com_loadingMaxFps": (240, 0, 1000, 1)}, \
        T["registered"]


def strip(ctx, writes):
    """The writes outside the enhanced DLL's own statics, the import model's log (`log`) and where the thread's id
    is kept (0x7D there)."""
    dll = _map(ctx)
    own = {dll[n] + i for n in DVARS + ["s_nextScreen", "s_screenFrequency"] for i in range(8)}
    own |= {TLS_BLOCK + 0x38 + i for i in range(8)}
    return {k: v for k, v in writes.items() if k not in own and not sc.LOG <= k < sc.LOG + LOG_SIZE}


def log(writes):
    """The imports called, in order, as (tag, value), less the thread's id: P0120 also asks whether this is the main
    thread, before it updates the font atlas."""
    data = bytes(writes.get(sc.LOG + i, b"\0")[0] for i in range(LOG_SIZE))
    count = struct.unpack_from("<I", data)[0]
    assert 8 + 16 * count <= LOG_SIZE, count
    return [entry for entry in struct.iter_unpack("<QQ", data[8:8 + 16 * count]) if entry[0] != THREAD_ID]


def check_unchanged_in_game_and_after_the_cap(ctx):
    """CA_ACTIVE (no cap), and every input of the differential test whose original isn't held back by its own
    throttle: the same calls and writes as the original."""
    ctx.imports(IMPORTS)
    checked = 0
    for inp in sc.inputs(ctx.build):
        orig = ctx.m.call(ctx.original("SCR_UpdateScreen"), [], "void", inp["setup"], ctx.hooks(FAKES),
                          ctx.hooks(sc.OBSERVE))
        if isinstance(orig[0], str):
            continue
        # the original held back by its throttle (no calls): the enhanced one, uncapped, draws instead
        if not orig[3]:
            continue
        got = call(ctx, ctx.enhanced("SCR_UpdateScreen"), lambda w, s=inp["setup"]: (s(w), T.update(us=5_000_000, caps={
            "com_menuMaxFps": 0, "com_loadingMaxFps": 0})) and None)
        assert got[3] == orig[3], f"calls differ: {got[3]} != {orig[3]}"
        assert strip(ctx, got[2]) == strip(ctx, orig[2]), "writes differ"
        assert log(got[2]) == log(orig[2]), "imports differ"
        checked += 1
    assert checked > 150, checked


def check_uncapped_draws_every_call(ctx):
    ctx.imports(IMPORTS)
    for state in range(10):
        for gap in (0, 1, 5, 15, 16, 32, 1000):
            p = params(state=state, last=100000 - gap)
            caps = {"com_menuMaxFps": 0, "com_loadingMaxFps": 0}
            got = call(ctx, ctx.enhanced("SCR_UpdateScreen"), enhanced_setup(ctx, p, 7_000_000, caps))
            assert drew(ctx, got), f"state {state}, {gap} ms after the last: held back"
            want = ctx.m.call(ctx.original("SCR_UpdateScreen"), [], "void", sc.setup(ctx.build, params(
                state=state, last=100000 - 1000)), ctx.hooks(FAKES), ctx.hooks(sc.OBSERVE))
            assert got[3] == want[3], f"state {state}: {got[3]} != {want[3]}"


def check_caps_set_the_rate(ctx):
    ctx.imports(IMPORTS)
    dll = _map(ctx)
    for state, name in ((0, "com_menuMaxFps"), (7, "com_menuMaxFps"), (8, "com_loadingMaxFps")):
        for cap in (30, 144, 240, 1000):
            other = "com_loadingMaxFps" if name == "com_menuMaxFps" else "com_menuMaxFps"
            caps = {name: cap, other: 7}  # the other cap must not matter
            next_screen, frequency, draws = 0, 0, 0
            for step in range(1000):  # half a second of calls, one every 500 us
                us = 1_000_000 + step * 500
                p = params(state=state, time=us // 1000, last=0x40000000)
                got = call(ctx, ctx.enhanced("SCR_UpdateScreen"),
                           enhanced_setup(ctx, p, us, caps, next_screen, frequency))
                held = not drew(ctx, got)
                if held:
                    assert got[3] == [], f"{name} {cap}: a held-back call did {got[3]}"
                draws += not held
                next_screen = struct.unpack("<q", read(got[2], dll["s_nextScreen"], 8,
                                                       struct.pack("<q", next_screen)))[0]
                frequency = struct.unpack("<q", read(got[2], dll["s_screenFrequency"], 8,
                                                     struct.pack("<q", frequency)))[0]
            assert abs(draws - cap / 2) <= 1, f"state {state}, {name} {cap}: {draws} updates in half a second"


CHECKS = [check_registration_defaults, check_unchanged_in_game_and_after_the_cap, check_uncapped_draws_every_call,
          check_caps_set_the_rate]
