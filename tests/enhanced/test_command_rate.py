"""P0058 (B0137): commands at most once a millisecond, packets at most every 8 ms (Store MP and ZM).

CL_CreateNewCommands, on tests/differential/test_cl_new_commands_store.py's inputs with the frame time and
CL_SkippedFrametimeBase's total varied:
- a frame in the game in the same millisecond as the last command (frame_msec 0, the same serverTime, no migration)
  makes no command: nothing changes but the skipped frame time, which grows by this frame's, and nothing is called;
- any other frame is the original, except that CL_CreateCmd sees the skipped frame time added to this frame's, which
  is put back afterwards, and the total is cleared.
CL_SendCmd, on tests/differential/test_cl_send_cmd.py's inputs: the original's decision, except that to a host on
the internet a packet goes once 8 ms have passed, not 33.
"""
import struct

import test_cl_new_commands_store as nc
import test_cl_send_cmd as sc

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0058"
SEEN = {}


def f32(v):
    return struct.unpack("<f", struct.pack("<f", v))[0]


def skipped_total(ctx):
    got = ctx.m.call(ctx.enhanced("CL_SkippedFrametimeBase"), [0], "uint64")
    assert not isinstance(got[0], str), got[0]
    return got[0]


def create_cmd(cls):
    def fake(mu):
        SEEN["frametime_base"] = struct.unpack("<f", bytes(mu.mem_read(cls + 0x154, 4)))[0]
        return nc.create_cmd(mu)
    return fake


def new_commands(ctx, fn, p, frame_msec, frametime, skipped, total):
    cls = nc.va(ctx.build, "cls")
    base = nc.setup(ctx.build, p)

    def run(w):
        base(w)
        w.write(nc.va(ctx.build, "frame_msec"), struct.pack("<I", frame_msec))
        w.write(cls + 0x154, struct.pack("<f", frametime))
        w.write(total, struct.pack("<f", skipped))
    SEEN.clear()
    fakes = dict(nc.FAKES, CL_CreateCmd=create_cmd(cls))
    got = ctx.m.call(fn, [0], "void", run, ctx.hooks(fakes), ctx.hooks(nc.OBSERVE))
    assert not (isinstance(got[0], str) and got[0]), got[0]
    return got, dict(SEEN)


def calls(ctx, got):
    return [(ctx.canon.code(c[0]),) + tuple(c[1:]) if isinstance(c[0], int) else c for c in got[3]]


def check_one_command_a_millisecond(ctx):
    total = skipped_total(ctx)
    skips = made = 0
    for k, p in enumerate(nc.params()):
        for frame_msec, frametime, skipped in ((0, 0.0004, 0.0), (0, 0.0002, 0.0007), (1, 0.001, 0.0005), (16, 0.016, 0.0)):
            got, seen = new_commands(ctx, ctx.enhanced("CL_CreateNewCommands"), p, frame_msec, frametime, skipped, total)
            want, _ = new_commands(ctx, ctx.original("CL_CreateNewCommands"), p, frame_msec, frametime, skipped, total)
            g, w = ctx.canon.writes(got[2]), ctx.canon.writes(want[2])
            mine = {a: g.pop(a) for a in list(g) if total <= a < total + 8}
            skip = (p["state"] == 10 and p["migration"] in (0, 3) and frame_msec == 0
                    and p["lastTime"] == p["serverTime"])
            value = struct.unpack("<f", b"".join(mine.get(total + i, struct.pack("<f", skipped)[i:i + 1])
                                                for i in range(4)))[0]
            if skip:
                skips += 1
                assert g == {} and calls(ctx, got) == [], (k, frame_msec)
                assert value == f32(f32(skipped) + f32(frametime)), (k, value)
                continue
            assert g == w, (k, frame_msec, sorted(set(g) ^ set(w))[:6])
            assert calls(ctx, got) == calls(ctx, want), k
            if seen:  # CL_CreateCmd ran: it saw the skipped time added, and the total is cleared
                made += 1
                assert seen["frametime_base"] == f32(f32(frametime) + f32(skipped)), (k, seen)
                assert value == 0.0, (k, value)
            else:
                assert value == f32(skipped), (k, value)
    assert skips > 30 and made > 300, (skips, made)


def check_packets_every_8_ms(ctx):
    sent = 0
    for k, p in enumerate(sc.params()):
        def call(fn):
            got = ctx.m.call(fn, [0], "void", sc.setup(ctx.build, p), ctx.hooks(sc.FAKES), ctx.hooks(sc.OBSERVE))
            assert not (isinstance(got[0], str) and got[0]), got[0]
            return len(got[3])
        want, got = call(ctx.original("CL_SendCmd")), call(ctx.enhanced("CL_SendCmd"))
        internet = (p["demoState"] != 2 and p["state"] not in (1, 3) and p["migration"] != 2
                    and (p["state"] in (9, 10) or p["realtime"] - p["lastPacketSentTime"] >= 1000)
                    and p["type"] != 2 and p["ip"][0] != 10)
        if internet:
            elapsed = p["realtime"] - p["sent"][(p["sequence"] - 1) & p["mask"]]
            assert want == int(elapsed >= 33) and got == int(elapsed >= 8), (k, elapsed, want, got)
            sent += 8 <= elapsed < 33
        else:
            assert got == want, k
    assert sent > 10, sent


CHECKS = [check_one_command_a_millisecond, check_packets_every_8_ms]
