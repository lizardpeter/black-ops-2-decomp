"""P0055 (B0029): winvoice_mic_mute mutes the microphone in Record_QueueAudioDataForEncoding (Store MP and ZM).

On every input of tests/differential/test_record_store.py:
- with winvoice_mic_mute off (or not registered), the enhanced build is the original: the same result, writes and
  calls;
- with it on, the enhanced build does what the original does for the same block with the talk key up and no WebM
  stream running (nothing encoded or fed to a stream; packets already queued are still sent), and the voice level
  reads 0. The samples are still scaled in place, as the original does before anything else.
"""
import struct

import test_record_store as rec

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0055"
NAME = "Record_QueueAudioDataForEncoding"
MUTE_DVAR = rec.DVARS + 0x100  # dvar slot 2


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
            want, got = call(ctx, ctx.original(NAME), s), call(ctx, ctx.enhanced(NAME), s)
            assert got[0] == want[0], (k, mute)
            assert ctx.canon.writes(got[2]) == ctx.canon.writes(want[2]), (k, mute)
            assert calls(ctx, got) == calls(ctx, want), (k, mute)


def check_muted_sends_nothing(ctx):
    ctx.imports(rec.IMPORTS)
    level = rec.va(ctx.build, "voice_current_voicelevel")
    sent = 0
    for k, p in enumerate(rec.params()):
        got = call(ctx, ctx.enhanced(NAME), with_mute(ctx.build, p, True))
        silent = dict(p, talk=0, stream=False)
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


CHECKS = [check_unmuted_is_the_original, check_muted_sends_nothing]
