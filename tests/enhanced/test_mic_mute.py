"""P0055 (B0029) and P0056 (B0012) in Record_QueueAudioDataForEncoding (Store MP and ZM).

P0056: a sample scaled out of the 16-bit range is clipped instead of wrapping. The original is the reference with the
block it would have seen had the samples already been clipped (scaled and clipped here, then a gain of 1), so every
other effect (level, stream feed, encoding, packets) is checked against the original too.

P0055: winvoice_mic_mute mutes the microphone in Record_QueueAudioDataForEncoding (Store MP and ZM).

On every input of tests/differential/test_record_store.py:
- with winvoice_mic_mute off (or not registered), the enhanced build is the original: the same result, writes and
  calls;
- with it on, the enhanced build does what the original does for the same block with the talk key up and no WebM
  stream running (nothing encoded or fed to a stream; packets already queued are still sent), and the voice level
  reads 0. The samples are still scaled in place, as the original does before anything else.
"""
import struct

import numpy as np

import test_record_store as rec

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0055"  # and P0056
NAME = "Record_QueueAudioDataForEncoding"
MUTE_DVAR = rec.DVARS + 0x100  # dvar slot 2


def scaled(p):
    """The samples the callback should leave, and whether any was out of range (None when it doesn't scale)."""
    if p["bps"] != 2 or p["count"] <= 0:
        return None, False
    n = min(p["count"], len(p["samples"]))
    raw = [int(np.float32(v) * np.float32(p["scaler"])) for v in p["samples"][:n]]
    return [min(32767, max(-32768, v)) for v in raw] + p["samples"][n:], any(v != min(32767, max(-32768, v)) for v in raw)


def clipped(p):
    """The original's input that matches what P0056 does with p."""
    samples, out = scaled(p)
    return dict(p, samples=samples, scaler=1.0) if out else p


def with_mute(build, p, mute):
    base = rec.setup(build, p)

    def run(w):
        base(w)
        if mute is None:
            w.write(rec.va(build, "winvoice_mic_mute"), struct.pack("<Q", 0))
        else:
            w.write(rec.va(build, "winvoice_mic_mute"), struct.pack("<Q", rec.dvar(w, 2, 1, int(mute))))
    return run


def call(ctx, fn, setup):
    got = ctx.m.call(fn, [rec.HEAP], "int", setup, ctx.hooks(rec.FAKES), ctx.hooks(rec.OBSERVE))
    assert not isinstance(got[0], str), got[0]
    return got


def calls(ctx, got):
    return [(ctx.canon.code(c[0]),) + tuple(c[1:]) if isinstance(c[0], int) else c for c in got[3]]


def check_unmuted_is_the_original(ctx):
    ctx.imports(rec.IMPORTS)
    for k, p in enumerate(rec.params()):
        for mute in (None, False):
            s = with_mute(ctx.build, p, mute)
            want = call(ctx, ctx.original(NAME), with_mute(ctx.build, clipped(p), mute))
            got = call(ctx, ctx.enhanced(NAME), s)
            assert got[0] == want[0], (k, mute)
            assert ctx.canon.writes(got[2]) == ctx.canon.writes(want[2]), (k, mute)
            assert calls(ctx, got) == calls(ctx, want), (k, mute)


def check_muted_sends_nothing(ctx):
    ctx.imports(rec.IMPORTS)
    level = rec.va(ctx.build, "voice_current_voicelevel")
    sent = 0
    for k, p in enumerate(rec.params()):
        got = call(ctx, ctx.enhanced(NAME), with_mute(ctx.build, p, True))
        silent = dict(clipped(p), talk=0, stream=False)
        want = call(ctx, ctx.original(NAME), with_mute(ctx.build, silent, True))
        assert got[0] == want[0] == 0, (k, got[0], want[0])
        assert calls(ctx, got) == calls(ctx, want), (k, calls(ctx, got)[:4], calls(ctx, want)[:4])
        g, w = ctx.canon.writes(got[2]), ctx.canon.writes(want[2])
        for va in range(level, level + 4):
            g.pop(va, None)
            w.pop(va, None)
        assert g == w, (k, sorted(set(g) ^ set(w))[:8], [a for a in g if a in w and g[a] != w[a]][:8])
        assert struct.unpack("<f", b"".join(got[2].get(level + i, b"\0") for i in range(4)))[0] == 0.0, k
        sent += p["talk"] and p["clVoice"] not in (None, (1, 0), (0, "0"))
    assert sent > 40, sent  # inputs where the original would have encoded and sent the block


def check_loud_samples_clip(ctx):
    ctx.imports(rec.IMPORTS)
    samples = [30000, -30000, 21845, -21846, 32767, -32768, 100, -100]
    p = dict(rec.params()[0], samples=samples * 40, scaler=1.5, talk=0)
    got = call(ctx, ctx.enhanced(NAME), with_mute(ctx.build, p, False))
    # the block is on the scratch heap, which isn't journaled; the level is the average of what the samples became
    level = rec.va(ctx.build, "voice_current_voicelevel")
    total = np.float32(0)
    for v in [32767, -32768, 32767, -32768, 32767, -32768, 150, -150] * 40:
        total = np.float32(abs(v)) + total
    want = float(total / np.float32(len(samples) * 40))
    assert want > 24000, want  # clipped about 24613; wrapped (45000 to -20536, ...) about 17460
    have = struct.unpack("<f", b"".join(got[2][level + i] for i in range(4)))[0]
    assert have == want, (have, want)
    out = sum(scaled(q)[1] for q in rec.params())
    assert out > 10, out  # inputs of the other checks with a sample out of range


CHECKS = [check_unmuted_is_the_original, check_muted_sends_nothing, check_loud_samples_clip]
