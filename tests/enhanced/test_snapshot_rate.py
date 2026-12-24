"""P0060: SV_RunEventLoop sends the snapshot rounds due between game frames (Store MP and ZM).

On tests/differential/test_sv_main_mp.py's inputs, with sv_snapshotRate unset, 20 or 21 to 125, the game clock
between frames or catching up (svs.time against sv.levelTime), any residual toward the next frame, and the rounds
already sent this frame in any state:
- unset or 20, it is the original;
- otherwise it is the original plus, after the packets and only while sv.allowNetPackets is set and svs.time has
  caught up with sv.levelTime, one SV_SendSnapshotRound (faked: it records svs.time) exactly when elapsed * rate / 1000
  rounds have passed and that is more than were sent this frame, at svs.time + that many * 1000 / rate (between 1 and
  49 ms), with svs.time put back after it; the state then records the frame and the rounds sent. elapsed is the
  residual plus the real milliseconds since com_frameTime (Sys_Milliseconds, from timeGetTime, modelled), at most 49:
  the main thread counts the residual only at its own frames, which may be far apart.
"""
import random
import struct

import test_com_startup as cs
import test_sv_main_mp as ev

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0060"
RATE_DVAR = ev.OBJECTS + 0x1E0000
BUILD = ["t6mp_msstore"]  # the build the running check is for


def va(name):
    return ev.va(BUILD[0], name)


def clock():  # com_frameTime, sys_timeBase, and Sys_Milliseconds' first-call flag
    return va("com_frameTime"), va("sys_timeBase"), va("t6s@win32/win_shared.cpp@Sys_Milliseconds@initialized")
S = {}
rng = random.Random(0x600)


def state_va(ctx):
    got = ctx.m.call(ctx.enhanced("SV_SnapshotRounds"), [], "uint64")
    assert not isinstance(got[0], str), got[0]
    return got[0]


def fake_round(mu):
    S["rounds"].append(struct.unpack("<i", bytes(mu.mem_read(va("svs") + 0xB84, 4)))[0])


def setup(ctx, p, q, state):
    base = ev.setup(BUILD[0], p)

    def run(w):
        base(w)
        S["rounds"] = []
        sv, svs = va("sv"), va("svs")
        w.write(svs + 0xB84, struct.pack("<i", q["time"]))
        w.write(sv + 8, struct.pack("<ii", q["residual"], q["levelTime"]))
        w.write(RATE_DVAR + 0x18, struct.pack("<i", 6))
        w.write(RATE_DVAR + 0x20, struct.pack("<i", q["rate"] or 0))
        w.write(state, struct.pack("<Qii", RATE_DVAR if q["rate"] else 0, q["frameTime"], q["sent"]))
        COM_FRAMETIME, SYS_TIMEBASE, INITIALIZED = clock()
        w.write(COM_FRAMETIME, struct.pack("<i", q["now"] - q["since"]))
        w.write(SYS_TIMEBASE, struct.pack("<i", 0))
        w.write(INITIALIZED, struct.pack("<i", 1))
    return run


def cases():
    out = []
    for p in ev.params():
        for _ in range(12):
            time = rng.choice([5000, 123450])
            out.append((p, {"rate": rng.choice([None, 20, 21, 30, 60, 64, 100, 125, 125]), "time": time,
                            "levelTime": rng.choice([time, time, time, time + 50]), "residual": rng.randrange(50),
                            "since": rng.choice([0, 0, rng.randrange(20), rng.randrange(80)]),
                            "now": rng.randrange(1 << 30),
                            "frameTime": rng.choice([time, time, -1, time - 50]), "sent": rng.randrange(7)}))
    return out


def time_get_time(m, mu):
    ev.result(mu, S["now"])


def run(ctx, fn, setup_):
    S["rounds"] = []
    got = ctx.m.call(fn, [], "void", setup_, ctx.hooks({**ev.FAKES, "SV_SendSnapshotRound": fake_round}),
                     ctx.hooks(ev.OBSERVE))
    assert not (isinstance(got[0], str) and got[0]), got[0]
    return got, list(S["rounds"])


def check_rounds_between_frames(ctx):
    BUILD[0] = ctx.build
    ctx.imports({**ev.IMPORTS, "winmm.dll!timeGetTime": (time_get_time, 0)})
    state = state_va(ctx)
    svs_time = va("svs") + 0xB84
    sent_any = 0
    for k, (p, q) in enumerate(cases()):
        S["now"] = q["now"]
        s = setup(ctx, p, q, state)
        got, rounds = run(ctx, ctx.enhanced("SV_RunEventLoop"), s)
        want, _ = run(ctx, ctx.original("SV_RunEventLoop"), s)
        g, w = ctx.canon.writes(got[2]), ctx.canon.writes(want[2])
        mine = {a: g.pop(a) for a in list(g) if state <= a < state + 16}
        assert g == w, (k, sorted(set(g) ^ set(w))[:6])  # svs.time put back; the rest as the original
        assert [c[1:] for c in got[3]] == [c[1:] for c in want[3]], k
        active = q["rate"] is not None and q["rate"] > 20 and p["allow"] and q["time"] == q["levelTime"]
        expect = []
        frame, sent = q["frameTime"], q["sent"]
        if active:
            if frame != q["time"]:
                frame, sent = q["time"], 0
            due = min(q["residual"] + q["since"], 49) * q["rate"] // 1000
            offset = due * 1000 // q["rate"]
            if due > sent and 0 < offset < 50:
                expect, sent = [q["time"] + offset], due
        assert rounds == expect, (k, q, rounds, expect)
        sent_any += bool(expect)
        new = b"".join(mine.get(state + 8 + i, struct.pack("<ii", q["frameTime"], q["sent"])[i:i + 1]) for i in range(8))
        assert struct.unpack("<ii", new) == (frame, sent), (k, struct.unpack("<ii", new), (frame, sent))
    assert sent_any > 50, sent_any


def check_rate_registered_once(ctx):
    """sv_snapshotRate: an int, 20 (the original) by default, 20 to 125, archived (1); registered once."""
    BUILD[0] = ctx.build
    state = state_va(ctx)
    calls = []

    def register(mu):
        calls.append((cs.cstr(mu, ev.arg(mu, 0)), ev.arg(mu, 1) & 0xFFFFFFFF, ev.arg(mu, 2) & 0xFFFFFFFF,
                      ev.arg(mu, 3) & 0xFFFFFFFF, struct.unpack("<I", bytes(mu.mem_read(mu.reg_read(ev.x86.UC_X86_REG_RSP) + 0x28, 4)))[0]))
        return RATE_DVAR
    for before in (0, RATE_DVAR):
        calls.clear()
        got = ctx.m.call(ctx.enhanced("SV_SnapshotRate_Register"), [], "void",
                         lambda w: w.write(state, struct.pack("<Q", before)), ctx.hooks({"_Dvar_RegisterInt": register, "SV_GameTick_Install": lambda mu: 0, "CL_KeepMoreSnapshots": lambda mu: 0}))
        assert not (isinstance(got[0], str) and got[0]), got[0]
        assert calls == ([] if before else [("sv_snapshotRate", 20, 20, 125, 1)]), calls
        assert struct.unpack("<Q", b"".join(got[2].get(state + i, struct.pack("<Q", before)[i:i + 1])
                                            for i in range(8)))[0] == RATE_DVAR


CHECKS = [check_rounds_between_frames, check_rate_registered_once]
