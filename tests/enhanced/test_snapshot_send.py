"""P0170: snapshots above 20 a second reach the players of an online session (B0248, Store MP and ZM).

SV_SendMessageToClient and SV_RateMsec on tests/differential/test_sv_snapshot_send.py's clients:
- with sv_snapshotRate unset or 20 they are the original's, writes and calls;
- above 20, while the host keeps up, a player over the internet in an online or offline session is due at once (each
  round), or one snapshot's time later for each unanswered one past 250 ms of them, up to a second; the rate and the
  heuristic aren't asked, and everything else is the original's. A LAN session, the host's own player, a client that
  isn't in yet and the end of a flushed message are as before;
- while the host's frames run late, most players' pings are bad, or the time to recover from either hasn't passed, it is
  the original's again, and the first two start that time over.
"""
import struct

import symbols
import test_snapshot_rate as rate_test
import test_sv_snapshot_send as send
from harness import OBJECTS

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0170"
RATE, FRAMES, RECOVER = OBJECTS + 0x54000, OBJECTS + 0x54100, OBJECTS + 0x54200
TIME = 50000
host = {"bad pings": 0}


def prepare(ctx):
    rate_test.BUILD[0] = ctx.build
    va = lambda name: symbols.resolve(ctx.build, name)[0]
    send.AT.update({"svs": va("svs"), "sv": va("sv"), "session": va("store_sessionModeFlags"),
                    "throttled": va("sv_onlineHostSnapshotRateThrottled"),
                    "clock started": va("t6s@win32/win_shared.cpp@Sys_Milliseconds@initialized"),
                    "clock base": va("sys_timeBase")})
    ctx.imports(send.IMPORTS)
    boost = [va("sv_rateBoostingSuspendBadFramesCPU"), va("sv_rateBoostingRecoverTime")]
    state = rate_test.state_va(ctx)

    def setup(kw, rate, late=0, bad_pings=0, suspended=0):
        base = send.setup(**kw)

        def go(w):
            base(w)
            host["bad pings"] = bad_pings
            for dvar, value in ((RATE, rate or 0), (FRAMES, 5), (RECOVER, 7)):
                w.write(dvar + 0x18, struct.pack("<i4xi", 6, value))
            w.write(state, struct.pack("<Qii", RATE if rate else 0, -1, 0))
            w.write(boost[0], struct.pack("<Q", FRAMES))
            w.write(boost[1], struct.pack("<Q", RECOVER))
            w.write(va("svs") + 0xF020, struct.pack("<ii", suspended, late))
        return go
    return setup


def call(ctx, fn, args, setup, ret="void"):
    fakes = dict(send.FAKES, SV_DoISuckAsHost=lambda mu: host["bad pings"])
    got = ctx.m.call(fn, args, ret, setup, ctx.hooks(fakes), ctx.hooks(send.CALLS))
    assert not (isinstance(got[0], str) and got[0]), got[0]
    return got[0], ctx.canon.writes(got[2]), [c[1:] for c in got[3]]


def field(writes, at, before):
    return struct.unpack("<i", b"".join(writes.get(at + i, struct.pack("<i", before)[i:i + 1]) for i in range(4)))[0]


def drop(writes, *fields):
    return {a: b for a, b in writes.items() if not any(f <= a < f + 4 for f in fields)}


def both(ctx, setup, kw):
    args = [send.MESSAGE, send.CLIENT, kw.get("reliable", 0)]
    return (call(ctx, ctx.enhanced("SV_SendMessageToClient"), args, setup),
            call(ctx, ctx.original("SV_SendMessageToClient"), args, setup))


def check_default_rate_is_the_original(ctx):
    setup = prepare(ctx)
    for rate in (None, 20):
        for kw in send.SENDS:
            mine, original = both(ctx, setup(kw, rate), kw)
            assert mine == original, (rate, kw)
        for kw in send.RATES:
            s = setup(kw, rate)
            assert call(ctx, ctx.enhanced("SV_RateMsec"), [send.CLIENT, 0], s, "int")[0] == \
                call(ctx, ctx.original("SV_RateMsec"), [send.CLIENT, 0], s, "int")[0], (rate, kw)


NEXT, DELAYED = send.CLIENT + 0x580C, send.CLIENT + 0xC


def check_fast_rate_reaches_players(ctx):
    setup = prepare(ctx)
    fast = 0
    for rate in (21, 60, 100, 125):
        for kw in send.SENDS + [{"behind": n} for n in (10, 24, 25, 26, 30, 31, 32, 60, 190)]:
            mine, original = both(ctx, setup(kw, rate), kw)
            throttled_host = kw.get("throttled") and kw.get("session", 4) & 4
            over_internet = kw.get("session", 4) != 2 and (kw.get("address", 4) != send.LOOPBACK or throttled_host)
            flushed = kw.get("flush") and kw.get("fragments")
            if not over_internet or kw.get("connection", 5) <= 3:
                assert mine == original, (rate, kw)
                continue
            behind = 0 if kw.get("delta") == -1 else 201 - kw["delta"] if "delta" in kw else kw.get("behind", 1)
            over = behind - rate // 4
            wait = -1 if over <= 0 or flushed else min(over * 1000 // rate, 1000)
            assert field(mine[1], NEXT, -1) == TIME + wait, (rate, kw, field(mine[1], NEXT, -1) - TIME, wait)
            if not flushed:
                assert field(mine[1], DELAYED, 7) == 0
            assert drop(mine[1], NEXT, DELAYED) == drop(original[1], NEXT, DELAYED), (rate, kw)
            assert [c for c in mine[2] if c] == [c for c in original[2] if c], (rate, kw)  # but for those with no arguments
            fast += wait == -1
        for kw in send.RATES:
            assert call(ctx, ctx.enhanced("SV_RateMsec"), [send.CLIENT, 0], setup(kw, rate), "int")[0] == -1
    assert fast > 40, fast


def check_struggling_host_falls_back(ctx):
    setup = prepare(ctx)
    timeout = send.AT["svs"] + 0xF020
    for trouble in ({"late": 6}, {"late": 40}, {"bad_pings": 1}, {"suspended": TIME + 1}, {"suspended": TIME + 5000}):
        for kw in ({}, {"heuristic": 50}, {"behind": 9}, {"sent": send.HEAVY}, {"sent": send.BUSY}):
            mine, original = both(ctx, setup(kw, 100, **trouble), kw)
            # a write is recorded with the eight bytes it is in: the count after the timeout comes along
            assert drop(mine[1], timeout, timeout + 4) == original[1], (trouble, kw)
            restarted = "suspended" not in trouble
            assert field(mine[1], timeout, trouble.get("suspended", 0)) == \
                (TIME + 7000 if restarted else trouble["suspended"]), (trouble, kw)
    for fine in ({"late": 5}, {"suspended": TIME}):
        mine, _ = both(ctx, setup({}, 100, **fine), {})
        assert field(mine[1], NEXT, -1) == TIME - 1, fine


CHECKS = [check_default_rate_is_the_original, check_fast_rate_reaches_players, check_struggling_host_falls_back]
