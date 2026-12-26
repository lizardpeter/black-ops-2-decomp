"""P0157: DB_FindXAssetHeader against the original, for made-up states of the loader: what is found at each look, which
events are set, whose thread it is, how long the caller waits. The same answer, the same calls in the same order and
the same asset marked as used, except where the render thread draws a loading screen after the zones are read: it gets
the default asset, or the entry there is, where the original goes on waiting (B0211)."""
import random
import struct

import symbols

from unicorn import x86_const as x86

BUILDS = ["t6zm_msstore"]
PATCH = "P0157"
MAIN, RENDER, DATABASE, OTHER = 0x11, 0x22, 0x33, 0x44
EVENTS = {"s_databaseCompletedEvent": 0x1001, "s_databaseCompletedEvent2": 0x1002, "?store_144070008@@3PEAXEA": 0x1003}
READY, READY2, START = 0x1001, 0x1002, 0x1003
LIMIT = 6       # Sleep calls after which a wait counts as one that never ends
TYPES = [5, 7, 0x18, 0x1E, 0x29, 0x2C, 0x2E, 0x30, 0x34, 0x37, 0x38, 0x39]
NAMES = ["black", "maps/so_zclassic_zm_transit.d3dbsp", "maps/so_x_mp_dock.d3dbsp", "maps/so_a.d3d", "maps/mp/a.d3dbsp"]


def run(ctx, function, state):
    calls, entry, w_ = [], {}, {}
    looks, events, clock = list(state["looks"]), dict(state["events"]), [state["time"]]
    va = lambda name: symbols.resolve(ctx.build, name)[0]

    def text(mu, register):
        return ctx.m.read_cstr(mu.reg_read(register)).decode()

    def find(mu):
        found = looks.pop(0) if len(looks) > 1 else looks[0]
        calls.append(("find", mu.reg_read(x86.UC_X86_REG_ECX), text(mu, x86.UC_X86_REG_RDX), found))
        return entry[found] if found else 0

    def default(mu):
        calls.append(("default", mu.reg_read(x86.UC_X86_REG_ECX), text(mu, x86.UC_X86_REG_RDX)))
        return entry["new"]

    def post_load(mu):
        calls.append("post-load")
        events[READY2] = True
        return 0

    def wait(_, mu):
        event = mu.reg_read(x86.UC_X86_REG_RCX)
        mu.reg_write(x86.UC_X86_REG_RAX, 0 if events[event] else 0x102)

    def sleep(_, mu):
        calls.append("sleep")
        if calls.count("sleep") > LIMIT:
            calls.append("waits on")
            ctx.m.end_call()

    def now(_, mu):
        clock[0] += 7
        mu.reg_write(x86.UC_X86_REG_RAX, clock[0])

    def section(name):
        return lambda _, mu: calls.append(name)
    ctx.imports({
        "kernel32.dll!WaitForSingleObject": (wait, 2), "kernel32.dll!Sleep": (sleep, 1),
        "kernel32.dll!GetCurrentThreadId": (lambda _, mu: mu.reg_write(x86.UC_X86_REG_RAX, state["thread"]), 0),
        "kernel32.dll!EnterCriticalSection": (section("enter"), 1),
        "kernel32.dll!LeaveCriticalSection": (section("leave"), 1), "winmm.dll!timeGetTime": (now, 0),
        "vcruntime140.dll!strstr": (lambda _, mu: mu.reg_write(x86.UC_X86_REG_RAX, 0), 2)})  # for what it prints

    def setup(w):
        w_["w"] = w
        for name, handle in EVENTS.items():
            w.u64(va(name), handle)
        for name, value in (("s_loadingGump", state["gump"]),):
            w.u32(va(name), value)
        w.u8(va("s_minimumFastFileLoaded"), state["minimum"])
        w.u8(va("g_initializing"), state["initializing"])
        w.u8(va("s_quitRequested"), 0)
        thread_ids = va("t6s@qcommon/threads.cpp@@threadId")
        w.u32(thread_ids, MAIN)
        w.u32(thread_ids + 4, RENDER)
        w.u32(va("s_databaseThreadId"), DATABASE)
        w.u8(va("r_glob") + 8, state["drawing"])
        for name, zone in (("zone", 3), ("default", 0), ("new", 0)):
            entry[name] = w.alloc(struct.pack("<IIQBBHI", 7, 0, 0x5000 + len(entry), zone, 0, 0, 0))
        w_["name"] = w.cstr(state["name"])
        w.m.mu.reg_write(x86.UC_X86_REG_RDX, w_["name"])
    # the name is the first thing setup allocates after the entries, always at the same place
    ctx.m.call(function, [], "void", lambda w: (setup(w), ctx.m.end_call()), None, None, {}, limit=1)
    got = ctx.m.call(function, [state["type"], w_["name"], 1, state["wait"] & 0xFFFFFFFF], "uint64", setup, ctx.hooks({
        "DB_FindXAssetEntry": find, "DB_CreateDefaultEntry": default, "Sys_GumpLoaded": post_load}))
    if calls[-1:] != ["waits on"]:
        assert not isinstance(got[0], str), got[0]
    used = [bytes(ctx.m.mu.mem_read(entry[n], 0x18))[0x11] for n in ("zone", "default", "new")]
    return None if calls[-1:] == ["waits on"] else got[0], calls, used


def states(rnd):
    for _ in range(2000):
        looks = [rnd.choice((None, None, "default", "zone")) for _ in range(rnd.randrange(1, 5))]
        yield {"looks": looks, "time": 1000, "type": rnd.choice(TYPES), "name": rnd.choice(NAMES),
               "events": {READY: rnd.random() < .6, READY2: rnd.random() < .3, START: rnd.random() < .3},
               "thread": rnd.choice((MAIN, RENDER, RENDER, RENDER, DATABASE, OTHER)), "gump": rnd.random() < .1,
               "minimum": rnd.random() < .5, "initializing": rnd.random() < .2, "drawing": rnd.random() < .7,
               "wait": rnd.choice((-1, -1, 0, 30))}


def check_against_the_original(ctx):
    original, enhanced = ctx.original("DB_FindXAssetHeader"), ctx.enhanced("DB_FindXAssetHeader")
    ended = equal = 0
    for state in states(random.Random(157)):
        want, got = run(ctx, original, state), run(ctx, enhanced, state)
        if got == want:
            equal += 1
            continue
        assert state["thread"] == RENDER and state["drawing"] and state["events"][READY] and \
            not state["events"][START] and not state["events"][READY2], (state, want, got)
        assert got[0] is not None and "sleep" not in got[1] and "post-load" not in got[1], (state, got)
        ended += want[0] is None
    assert ended > 30 and equal > 1500, (ended, equal)


def check_map_aliases(ctx):
    state = next(states(random.Random(157)))
    state.update(looks=["zone"], type=7)
    for name in ("maps/so_zclassic.d3dbsp", "maps/so__.d3dbsp", "maps/so_x_.d3dbsp",
                 "maps/so__mp_dock.d3dbsp", "maps/so_", "maps/so_.d3dbsp"):
        state["name"] = name
        result, calls, used = run(ctx, ctx.enhanced("DB_FindXAssetHeader"), state)
        assert result == 0x5000 and used == [1, 0, 0]
        assert calls == ["enter", ("find", 7, name, "zone"), "leave"], calls


CHECKS = [check_against_the_original, check_map_aliases]
